// Testing: a zone of Orbitals loaded straight away, from the F1 menu's Advanced tab (ui/menu/settings_tabs.cpp) or the
// control pipe (ctl.c `zone NAME`), to look for shader defects zone by zone without playing up to each one (owner,
// 08/12/2026: "choisir la zone et la load sans repasser par les menus").
//
// How: the game's own Blueprint function UOrbitalsCheckpoint...::LoadCheckpointWithTransition(UObject *WorldContext,
// FName CheckpointName, bool bMuteMusic) -> bool, called on Unreal's GameThread when it next calls one of the SDK's
// polling functions (cpu/hostfn.c calls zone_hostcall while a zone is pending). The first try polled from the npad
// reads alone and never ran: the game reads its pads on another thread (owner's run, 08/12/2026). Read in the 1.x
// executable (build id d6efcc0a51c1c792e1a83d986077ce97, 08/12/2026, scratch analysis of the owner's exefs):
//   main+0x441cfa0  its exec thunk, named by the reflection table's "LoadCheckpointWithTransition" (params WorldContext,
//                   CheckpointName (FName), bMuteMusic, ReturnValue; FUNC_Static | BlueprintCallable)
//   main+0x4530b80  the C++ function the thunk calls: x0 WorldContext, x1 the FName's 8 bytes, w2 bMuteMusic
//   main+0x2547e0   FName::FName(const TCHAR *, EFindName): x0 the FName written, x1 the UTF-16 name, w2 1 (add);
//                   5 786 call sites pass a wide string literal and 1
//   main+0x8ffb758  the GOT slot of GEngine (the thunk's first call is GEngine->GetWorldFromContextObject)
//   GEngine + 0xc10 UEngine::GameViewport (reflection: between LightMapDensityTextureName and DeferredCommands), whose
//                   GetWorld is the world the function needs
// The first words of each function are checked first: another build of the game logs the mismatch and loads nothing.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "host.h"
#include "platform/platform.h"
#include "zone.h"

#define LOAD_FN 0x4530b80ull
#define FNAME_FN 0x2547e0ull
#define GENGINE_GOT 0x8ffb758ull
#define GAME_VIEWPORT 0xc10ull

static const struct { uint64_t off; uint32_t words[4]; } SIGS[] = {
    {LOAD_FN, {0xd503237f, 0xa9bc7bfd, 0xa9015ff8, 0xa90257f6}},
    {FNAME_FN, {0xd503237f, 0xa9be7bfd, 0xf9000bf3, 0x910003fd}},
    {0x441cfa0, {0xd503237f, 0xd10103ff, 0, 0}},
};

static PlatMutex lock = PLAT_MUTEX_INIT;
static char pending[200];
volatile int32_t zone_hot;   // a zone waits: hostfn_entry calls zone_hostcall

int zone_request(const char *name) {
    if (!name || !*name || strlen(name) >= sizeof pending) return 0;
    plat_mutex_lock(&lock);
    snprintf(pending, sizeof pending, "%s", name);
    __atomic_store_n(&zone_hot, 1, __ATOMIC_RELEASE);
    plat_mutex_unlock(&lock);
    rt_log("zone: %s requested; loaded at the GameThread's next polling call", name);
    return 1;
}

static int build_matches(uint64_t base) {
    for (size_t i = 0; i < sizeof SIGS / sizeof *SIGS; i++)
        for (int k = 0; k < 4; k++) {
            uint32_t want = SIGS[i].words[k], got;
            if (!want) continue;
            memcpy(&got, (const void *)(uintptr_t)(base + SIGS[i].off + 4u * (unsigned)k), 4);
            if (got != want) {
                rt_log("zone: main+%#llx word %d is %08x, not %08x: another build of the game, nothing loaded",
                       (unsigned long long)SIGS[i].off, k, got, want);
                return 0;
            }
        }
    return 1;
}

// The name nn::os::SetThreadName gave the calling thread, as kernel_diag.c thread_name reads it: TLR + 0x1F8 points at
// the SDK's ThreadType, which holds a pointer to the text.
static int self_name(const Cpu *c, char *out, size_t cap) {
    if (!c->tpidrro || !plat_mem_readable(c->tpidrro + 0x1F8, 8)) return 0;
    uint64_t obj = *(const uint64_t *)(uintptr_t)(c->tpidrro + 0x1F8);
    if (!obj || (obj & 7) || !plat_mem_readable(obj, 0x200)) return 0;
    for (uint64_t off = 0; off < 0x200; off += 8) {
        uint64_t p = *(const uint64_t *)(uintptr_t)(obj + off);
        if (!p || (p >> 48) || !plat_mem_readable(p, 1)) continue;
        uint64_t room = 4096 - (p & 4095);
        const char *t = (const char *)(uintptr_t)p;
        size_t n = 0;
        while (n < room && n < 32 && t[n] >= 0x20 && t[n] <= 0x7e) n++;
        if (n < 3 || n >= 32 || n >= room || t[n]) continue;
        snprintf(out, cap, "%.*s", (int)n, t);
        return 1;
    }
    return 0;
}

// The SDK calls a level load may run inside: the polls of a frame, made outside any engine lock (Unreal's message pump
// and input). Any other call might be inside one.
static int polling(const char *fn) {
    static const char *const ok[] = {"GetNpadState", "TryPop", "GetKeyboardState", "GetMouseState", "GetCurrentFocusState",
                                     "GetOperationMode", "GetPerformanceMode", "GetDefaultDisplayResolution"};
    for (size_t i = 0; fn && i < sizeof ok / sizeof *ok; i++)
        if (strstr(fn, ok[i])) return 1;
    return 0;
}

// What the threads called while a zone waited, for the log when none fits: (thread, function) pairs, once each.
#define SEEN_MAX 48
static struct { char thread[32]; const char *fn; } seen[SEEN_MAX];
static int n_seen, seen_logged;

static void note(const char *thread, const char *fn) {
    for (int i = 0; i < n_seen; i++)
        if (seen[i].fn == fn && !strcmp(seen[i].thread, thread)) return;
    if (n_seen < SEEN_MAX) {
        snprintf(seen[n_seen].thread, sizeof seen[n_seen].thread, "%s", thread);
        seen[n_seen++].fn = fn;
    }
    if (n_seen == SEEN_MAX && !seen_logged) {
        seen_logged = 1;
        rt_log("zone: still waiting; host calls seen meanwhile (thread: function):");
        for (int i = 0; i < n_seen; i++) rt_log("zone:   %s: %s", seen[i].thread, seen[i].fn ? seen[i].fn : "?");
    }
}

static void load(Cpu *c, const char *name) {
    const RtLoaded *m = ldr_module(0);
    if (!m || !build_matches(m->base)) return;
    uint64_t got = *(const uint64_t *)(uintptr_t)(m->base + GENGINE_GOT);
    uint64_t engine = got ? *(const uint64_t *)(uintptr_t)got : 0;
    uint64_t viewport = engine ? *(const uint64_t *)(uintptr_t)(engine + GAME_VIEWPORT) : 0;
    if (!viewport) {
        rt_log("zone: %s: no game viewport yet (GEngine %#llx), nothing loaded", name, (unsigned long long)engine);
        return;
    }
    // the FName and its UTF-16 text below the game's stack pointer: guest memory the calls can read
    uint64_t sp = c->sp, at = (sp - 0x400) & ~15ull;
    uint16_t *text = (uint16_t *)(uintptr_t)(at + 16);
    size_t n = strlen(name);
    for (size_t i = 0; i < n; i++) text[i] = (uint8_t)name[i];
    text[n] = 0;
    *(uint64_t *)(uintptr_t)at = 0;
    c->sp = at;
    rt_call(c, m->base + FNAME_FN, 3, at, at + 16, (uint64_t)1);
    uint64_t fname = *(const uint64_t *)(uintptr_t)at;
    uint64_t ok = rt_call(c, m->base + LOAD_FN, 3, viewport, fname, (uint64_t)0) & 1;
    c->sp = sp;
    // its bool came back false for each of 12 zones that did load (owner's run, 08/12/2026): what it means is not known
    rt_log("zone: %s: LoadCheckpointWithTransition(viewport %#llx, FName %#llx) called, returned %d", name,
           (unsigned long long)viewport, (unsigned long long)fname, (int)ok);
}

void zone_hostcall(Cpu *c, const char *fn) {
    char thread[32];
    if (!self_name(c, thread, sizeof thread)) snprintf(thread, sizeof thread, "?");
    int game = !strcmp(thread, "GameThread");
    if (!game) {
        uint64_t lo = 0, size = 0;   // unnamed: the main thread, Unreal's GameThread on the console
        kern_main_stack(&lo, &size);
        game = !strcmp(thread, "?") && size && c->sp >= lo && c->sp <= lo + size;
    }
    plat_mutex_lock(&lock);
    if (!game || !polling(fn)) {
        note(thread, fn);
        plat_mutex_unlock(&lock);
        return;
    }
    int take = __atomic_exchange_n(&zone_hot, 0, __ATOMIC_ACQ_REL);
    char name[sizeof pending];
    snprintf(name, sizeof name, "%s", pending);
    n_seen = seen_logged = 0;
    plat_mutex_unlock(&lock);
    if (!take) return;
    rt_log("zone: %s: loading from %s's call to %s", name, thread, fn);
    // the host function this call was for runs after: it gets its arguments and registers back as they were
    Cpu saved = *c;
    load(c, name);
    memcpy(c->x, saved.x, sizeof c->x);
    memcpy(c->v, saved.v, sizeof c->v);
    c->nzcv = saved.nzcv, c->fpcr = saved.fpcr, c->fpsr = saved.fpsr, c->sp = saved.sp, c->pc = saved.pc;
}

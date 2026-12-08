// Testing: a zone of Orbitals loaded straight away, from the F1 menu's Advanced tab (ui/menu/settings_tabs.cpp) or the
// control pipe (ctl.c `zone NAME`), to look for shader defects zone by zone without playing up to each one (owner,
// 08/12/2026: "choisir la zone et la load sans repasser par les menus").
//
// How: the game's own Blueprint function UOrbitalsCheckpoint...::LoadCheckpointWithTransition(UObject *WorldContext,
// FName CheckpointName, bool bMuteMusic) -> bool, called on the game thread (Unreal's GameThread is the main thread),
// from a call the game thread makes every frame: its input poll (sdk/ov/ov_input.c calls zone_poll). Read in the 1.x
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
static volatile int32_t has_pending;

int zone_request(const char *name) {
    if (!name || !*name || strlen(name) >= sizeof pending) return 0;
    plat_mutex_lock(&lock);
    snprintf(pending, sizeof pending, "%s", name);
    __atomic_store_n(&has_pending, 1, __ATOMIC_RELEASE);
    plat_mutex_unlock(&lock);
    rt_log("zone: %s requested; loaded at the game thread's next input poll", name);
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

void zone_poll(Cpu *c) {
    if (!__atomic_load_n(&has_pending, __ATOMIC_ACQUIRE)) return;
    // the main thread only: Unreal's game thread, the one a level load belongs to
    uint64_t lo = 0, size = 0;
    kern_main_stack(&lo, &size);
    if (!size || c->sp < lo || c->sp > lo + size) return;
    char name[sizeof pending];
    plat_mutex_lock(&lock);
    int take = __atomic_exchange_n(&has_pending, 0, __ATOMIC_ACQ_REL);
    snprintf(name, sizeof name, "%s", pending);
    plat_mutex_unlock(&lock);
    if (!take) return;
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
    rt_log("zone: %s: LoadCheckpointWithTransition(viewport %#llx, FName %#llx) returned %s", name,
           (unsigned long long)viewport, (unsigned long long)fname, ok ? "true" : "false (no such checkpoint, or no world)");
}

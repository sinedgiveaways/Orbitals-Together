// Testing: a zone of Orbitals loaded straight away, from the F1 menu's Level tab (ui/menu/settings_tabs.cpp) or the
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
//
// LoadCheckpointWithTransition loads the checkpoint with the save's own tools, modules and flags: a chapter loaded
// from the F1 menu missed abilities and prompts the game's episode select gives (owner, 08/12/2026: Y only in place of
// Y, ZL and the lightning, no X prompt at the gunner's seat). The game's checkpoint load (main+0x4531b40) takes a load
// type (ECheckpointLoadType, from its reflection: 3 LoadWithTransition, 6 PostSaveGameLoad, 7 DebugLoad) and passes
// "debug" on to the level load for 7 only; its Blueprint entry LoadDebugCheckpoint is compiled out of this build (its
// thunk calls main+0x20), but the multicast it starts is not:
//   main+0x43dfae0  AOrbGameState::InitiateCheckpointLoad_Multicast(FName, uint8 LoadType, bool bMuteMusic), the call
//                   LoadCheckpointWithTransition ends with, on the world's game state
//   main+0x35e3fa0  UEngine::GetWorldFromContextObject(Object, EGetWorldErrorMode), its first call
//   UWorld + 0x1d8  the game state it reads
// So by default the zone is started as DebugLoad; ORBITALS_ZONE_LOAD=transition keeps LoadCheckpointWithTransition.
// The debug load alone gave chapter 7 its abilities but not chapter 9 its tools, and chapter 8 lacked its objective
// and some scenery on its first load only (owner, 08/12/2026): the checkpoint's own data is not all of it, and flags
// set during a load come too late for the level. So before the load, from the checkpoint's data and the checkpoints
// before it (CheckpointData.PreviousCheckpoint), as the reflection gives its 0xb0-byte layout (Name 0, MakiTool 0x10,
// OmuraTool 0x38, PreviousCheckpoint 0x60, Modules 0x68, GlobalFlags 0x88):
//   ClearAndAppendGlobalFlags(world, its flags), then AppendGlobalFlags for each one before it (main+0x45614a0, 0x4560f70)
//   EquipToolsAndModules(world, Maki's tool, Omura's tool, modules) (main+0x457e8c0), each from the nearest checkpoint
//   back along the chain that sets it
// The checkpoints are the checkpoint subsystem's (GameInstance subsystem of class main+0x44182b0, GetSubsystem
// main+0x34745c0 on GameInstance + 0x100, as LoadCheckpointWithTransition finds it): its data assets at +0x48 (TArray),
// each with its checkpoints at +0x30 (TArray of CheckpointData), as its checkpoint load (main+0x4531b40) reads them.
//
// From the game's menus (its front-end level) nothing loaded (owner, 08/12/2026): there is no game state of the game's
// class there, and no players in a level. Then the chapter is written into the save as where Continue resumes
// (sdk/fs/fs_host.c fs_save_set_checkpoint) and a notice asks the player to choose Continue in the game's menu: the
// game's LoadLastSavedCheckpointWithTransition (main+0x4530f10), called from here, started nothing there (owner's run,
// 08/12/2026: the game stays in its menus; a game needs its lobby and character select). Once the world has the game's
// game state (IsA main+0x3e5fd0 against the class main+0x43e10e0, as LoadCheckpointWithTransition checks it) for
// FRONT_SETTLE_NS, the chapter is loaded as above, with its flags, tools and modules.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "cfg.h"
#include "fs.h"
#include "host.h"
#include "platform/platform.h"
#include "ui/menu/menu.h"
#include "ui_text.h"
#include "zone.h"

#define LOAD_FN 0x4530b80ull
#define FNAME_FN 0x2547e0ull
#define GENGINE_GOT 0x8ffb758ull
#define GAME_VIEWPORT 0xc10ull
#define MULTICAST_FN 0x43dfae0ull
#define WORLD_FN 0x35e3fa0ull
#define WORLD_GAME_STATE 0x1d8ull
#define LOAD_DEBUG 7
#define SUBSYS_CLASS_FN 0x44182b0ull
#define GET_SUBSYSTEM_FN 0x34745c0ull
#define EQUIP_FN 0x457e8c0ull
#define FLAGS_SET_FN 0x45614a0ull
#define FLAGS_ADD_FN 0x4560f70ull
#define WORLD_GAME_INSTANCE 0x250ull
#define CP_SIZE 0xb0
#define CP_MAKI 0x10
#define CP_OMURA 0x38
#define CP_PREVIOUS 0x60
#define CP_MODULES 0x68
#define CP_FLAGS 0x88
#define GS_CLASS_FN 0x43e10e0ull
#define ISA_FN 0x3e5fd0ull
#define FRONT_SETTLE_NS 8000000000ull    // in the game this long after the Continue before the chapter's own load
#define FRONT_GIVE_UP_NS 600000000000ull    // the player goes through the game's menus meanwhile
#define FRONT_POLL_NS 250000000ull
#define VIEWPORT_WORLD 0x70ull   // UGameViewportClient::World (reflection: between MaxSplitscreenPlayers and GameInstance)
#define OBJECT_CLASS 0x10ull     // UObjectBase::ClassPrivate

static const struct { uint64_t off; uint32_t words[4]; } SIGS[] = {
    {LOAD_FN, {0xd503237f, 0xa9bc7bfd, 0xa9015ff8, 0xa90257f6}},
    {FNAME_FN, {0xd503237f, 0xa9be7bfd, 0xf9000bf3, 0x910003fd}},
    {0x441cfa0, {0xd503237f, 0xd10103ff, 0, 0}},
    {MULTICAST_FN, {0xd503237f, 0xb002c968, 0xf81d0fe1, 0xa9017bfd}},
    {WORLD_FN, {0xd503237f, 0xd10143ff, 0xa9037bfd, 0xa9044ff4}},
    {SUBSYS_CLASS_FN, {0xf002c7a8, 0xf9415100, 0xb4000040, 0xd65f03c0}},
    {GET_SUBSYSTEM_FN, {0xb40010e1, 0xd503237f, 0xa9bc7bfd, 0xa9015ff8}},
    {EQUIP_FN, {0xd503237f, 0xd101c3ff, 0xf9400008, 0xa9027bfd}},
    {FLAGS_SET_FN, {0xd503237f, 0xa9bd7bfd, 0xf9400008, 0xf9000bf5}},
    {FLAGS_ADD_FN, {0xd503237f, 0xa9bd7bfd, 0xf9400008, 0xf9000bf5}},
    {GS_CLASS_FN, {0xf002c948, 0xf9456d00, 0xb4000040, 0xd65f03c0}},
    {ISA_FN, {0xf9400008, 0xb4000128, 0x2a1f03e0, 0xb4000101}},
};

static PlatMutex lock = PLAT_MUTEX_INIT;
static char pending[200];
volatile int32_t zone_hot;   // a zone waits: hostfn_entry calls zone_hostcall
// From the menus (load): 0 none, 1 Continue called, waiting for the game; since: in the game from then (0: not yet)
static int front_stage;
static uint64_t front_started, front_since, front_polled;
static uint64_t front_menu_world, front_menu_gs_class;   // the menus' world and game state class, told apart from the game's

int zone_request(const char *name) {
    if (!name || !*name || strlen(name) >= sizeof pending) return 0;
    plat_mutex_lock(&lock);
    snprintf(pending, sizeof pending, "%s", name);
    front_stage = 0;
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

static uint64_t rd64(uint64_t a) { return a && plat_mem_readable(a, 8) ? *(const uint64_t *)(uintptr_t)a : 0; }
static int32_t rd32(uint64_t a) { return a && plat_mem_readable(a, 4) ? *(const int32_t *)(uintptr_t)a : 0; }

// The CheckpointData of the FName fname among the subsystem's data assets, or 0.
static uint64_t find_checkpoint(uint64_t sub, uint64_t fname) {
    uint64_t assets = rd64(sub + 0x48);
    int32_t na = rd32(sub + 0x50);
    for (int32_t i = 0; i < na && i < 4096; i++) {
        uint64_t a = rd64(assets + 8u * (uint64_t)i), arr = rd64(a + 0x30);
        int32_t n = rd32(a + 0x38);
        for (int32_t k = 0; k < n && k < 65536; k++) {
            uint64_t e = arr + (uint64_t)k * CP_SIZE;
            if (rd64(e) == fname) return e;
        }
    }
    return 0;
}

// The checkpoint's flags, tools and modules, with what the checkpoints before it set, before its load.
static void apply_progress(Cpu *c, uint64_t base, uint64_t world, uint64_t fname, const char *name) {
    uint64_t gi = rd64(world + WORLD_GAME_INSTANCE);
    if (!gi) return;
    uint64_t cls = rt_call(c, base + SUBSYS_CLASS_FN, 0);
    uint64_t sub = cls ? rt_call(c, base + GET_SUBSYSTEM_FN, 2, gi + 0x100, cls) : 0;
    uint64_t e = sub ? find_checkpoint(sub, fname) : 0;
    if (!e) {
        rt_log("zone: %s: no checkpoint data found (subsystem %#llx): flags, tools and modules left as they are", name,
               (unsigned long long)sub);
        return;
    }
    uint64_t chain[64];
    int n = 0;
    for (uint64_t x = e; x && n < 64; x = find_checkpoint(sub, rd64(x + CP_PREVIOUS))) {
        int again = 0;
        for (int k = 0; k < n; k++) again |= chain[k] == x;
        if (again) break;
        chain[n++] = x;
        if (!rd64(x + CP_PREVIOUS)) break;
    }
    rt_call(c, base + FLAGS_SET_FN, 2, world, e + CP_FLAGS);
    for (int k = 1; k < n; k++) rt_call(c, base + FLAGS_ADD_FN, 2, world, chain[k] + CP_FLAGS);
    // a tool is set when its soft path names a package (the FName after the weak pointer); modules when not empty
    uint64_t maki = 0, omura = 0, mods = 0;
    for (int k = 0; k < n; k++) {
        if (!maki && rd64(chain[k] + CP_MAKI + 8)) maki = chain[k] + CP_MAKI;
        if (!omura && rd64(chain[k] + CP_OMURA + 8)) omura = chain[k] + CP_OMURA;
        if (!mods && rd32(chain[k] + CP_MODULES + 8) > 0) mods = chain[k] + CP_MODULES;
    }
    if (maki && omura && mods) rt_call(c, base + EQUIP_FN, 4, world, maki, omura, mods);
    rt_log("zone: %s: flags of %d checkpoints back along the chain set; tools and modules %s (Maki's %s, Omura's %s, "
           "%d modules)", name, n, maki && omura && mods ? "equipped" : "not equipped: one is set nowhere on the chain",
           maki ? "found" : "none", omura ? "found" : "none", mods ? rd32(mods + 8) : 0);
}

static int load(Cpu *c, const char *name) {
    const RtLoaded *m = ldr_module(0);
    if (!m || !build_matches(m->base)) return 1;
    uint64_t got = *(const uint64_t *)(uintptr_t)(m->base + GENGINE_GOT);
    uint64_t engine = got ? *(const uint64_t *)(uintptr_t)got : 0;
    uint64_t viewport = engine ? *(const uint64_t *)(uintptr_t)(engine + GAME_VIEWPORT) : 0;
    if (!viewport) {
        rt_log("zone: %s: no game viewport yet (GEngine %#llx), nothing loaded", name, (unsigned long long)engine);
        return 1;
    }
    if (front_stage == 2) {   // zone_present found the game settled after the Continue
        front_stage = 0;
        rt_log("zone: %s: in the game, %.1f s after it was written into the save: the chapter's own load", name,
               (plat_now_ns() - front_started) / 1e9);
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
    const char *how = cfg_get("ORBITALS_ZONE_LOAD");   // "transition": the save's tools and modules, as before
    if (how && !strcmp(how, "transition")) {
        uint64_t ok = rt_call(c, m->base + LOAD_FN, 3, viewport, fname, (uint64_t)0) & 1;
        c->sp = sp;
        // its bool came back false for each of 12 zones that did load (owner's run, 08/12/2026): what it means is not known
        rt_log("zone: %s: LoadCheckpointWithTransition(viewport %#llx, FName %#llx) called, returned %d", name,
               (unsigned long long)viewport, (unsigned long long)fname, (int)ok);
        return 1;
    }
    uint64_t world = rt_call(c, m->base + WORLD_FN, 3, engine, viewport, (uint64_t)1);
    uint64_t gs = world ? *(const uint64_t *)(uintptr_t)(world + WORLD_GAME_STATE) : 0;
    uint64_t gs_class = gs ? rt_call(c, m->base + GS_CLASS_FN, 0) : 0;
    int in_game = gs_class && (rt_call(c, m->base + ISA_FN, 2, world + WORLD_GAME_STATE, gs_class) & 1);
    uint64_t now = plat_now_ns();
    if (!in_game) {   // the menus: where Continue resumes; the player chooses Continue
        int saved = fs_save_set_checkpoint(name) > 0;
        c->sp = sp;
        menu_notice(menu_text(saved ? UI_NOTICE_LEVEL_CONTINUE : UI_NOTICE_LEVEL_NOT_SAVED), 12);
        const char *follow = cfg_get("ORBITALS_ZONE_FOLLOW");   // 0: only the save, no load of its own afterwards
        if (!saved || (follow && !strcmp(follow, "0"))) {
            rt_log("zone: %s: in the menus (game state %#llx): %s", name, (unsigned long long)gs,
                   saved ? "written into the save (ORBITALS_ZONE_FOLLOW=0: nothing more)" : "could not be written into the save");
            return 1;
        }
        front_menu_world = world, front_menu_gs_class = gs ? rd64(gs + OBJECT_CLASS) : 0;
        front_started = now, front_since = 0;
        __atomic_store_n(&front_stage, 1, __ATOMIC_RELEASE);   // zone_present watches for the game from here
        rt_log("zone: %s: in the menus (game state %#llx): written into the save; the chapter's own load follows "
               "once Continue has started the game", name, (unsigned long long)gs);
        return 1;
    }
    if (gs) apply_progress(c, m->base, world, fname, name);
    if (gs) rt_call(c, m->base + MULTICAST_FN, 4, gs, fname, (uint64_t)LOAD_DEBUG, (uint64_t)0);
    c->sp = sp;
    rt_log("zone: %s: %s (world %#llx, game state %#llx, FName %#llx)", name,
           gs ? "InitiateCheckpointLoad_Multicast as DebugLoad called" : "no game state, nothing loaded",
           (unsigned long long)world, (unsigned long long)gs, (unsigned long long)fname);
    return 1;
}

// Whether the calling thread is the GameThread, once known: -1 not yet (no name yet), 0 no, 1 yes: while a zone waits
// every host call of every thread comes through here, and reading the thread's name takes system calls on Windows
// (plat_mem_readable). The wait for the game after the menus is not here but in zone_present.
static _Thread_local int8_t tl_game = -1;

void zone_hostcall(Cpu *c, const char *fn) {
    if (tl_game == 0) {   // not the GameThread: only noted for the log
        plat_mutex_lock(&lock);
        note("?", fn);
        plat_mutex_unlock(&lock);
        return;
    }
    char thread[32];
    int named = self_name(c, thread, sizeof thread);
    if (!named) snprintf(thread, sizeof thread, "?");
    int game = !strcmp(thread, "GameThread");
    if (!game) {
        uint64_t lo = 0, size = 0;   // unnamed: the main thread, Unreal's GameThread on the console
        kern_main_stack(&lo, &size);
        game = !named && size && c->sp >= lo && c->sp <= lo + size;
    }
    if (named || game) tl_game = (int8_t)game;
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

// The game's present (gfx/nvn/api/nvn_api_obj.c), after a chapter was written into the save from the menus: every
// FRONT_POLL_NS, memory reads only (the viewport's world and its game state's class against the menus' ones), and
// once the game has been there for FRONT_SETTLE_NS, the chapter's own load at the GameThread's next polling call. The
// wait was on the host-call hook before (zone_hot armed for minutes), and the Continue's load then never ended
// (owner, 08/12/2026: two runs, fine with ORBITALS_ZONE_FOLLOW=0).
void zone_present(void) {
    if (__atomic_load_n(&front_stage, __ATOMIC_ACQUIRE) != 1) return;
    uint64_t now = plat_now_ns();
    if (now - front_polled < FRONT_POLL_NS) return;
    front_polled = now;
    const RtLoaded *m = ldr_module(0);
    uint64_t got = m ? rd64(m->base + GENGINE_GOT) : 0, engine = rd64(got), viewport = engine ? rd64(engine + GAME_VIEWPORT) : 0;
    uint64_t w = rd64(viewport + VIEWPORT_WORLD), g = w ? rd64(w + WORLD_GAME_STATE) : 0, gc = g ? rd64(g + OBJECT_CLASS) : 0;
    // the world object is the menus' one again after the Continue (same address, owner's run 08/12/2026): only the game
    // state's class tells the game from the menus
    int there = viewport && w && gc && gc != front_menu_gs_class;
    static uint64_t logged;   // what the wait sees, every 10 s: why it did not end, if it does not
    if (now - logged > 10000000000ull) {
        logged = now;
        rt_log("zone: waiting %.0f s: viewport %#llx world %#llx (menus %#llx) game state %#llx class %#llx (menus %#llx)%s",
               (now - front_started) / 1e9, (unsigned long long)viewport, (unsigned long long)w,
               (unsigned long long)front_menu_world, (unsigned long long)g, (unsigned long long)gc,
               (unsigned long long)front_menu_gs_class, there ? ": in the game" : "");
    }
    plat_mutex_lock(&lock);
    if (front_stage != 1) {   // another zone asked for meanwhile
        plat_mutex_unlock(&lock);
        return;
    }
    if (!there) {
        front_since = 0;
        if (now - front_started > FRONT_GIVE_UP_NS) {
            front_stage = 0;
            rt_log("zone: %s: still not in the game %llu s after it was written into the save: given up", pending,
                   (unsigned long long)((now - front_started) / 1000000000ull));
        }
    } else if (!front_since) {
        front_since = now;
    } else if (now - front_since >= FRONT_SETTLE_NS) {
        front_stage = 2;
        __atomic_store_n(&zone_hot, 1, __ATOMIC_RELEASE);
    }
    plat_mutex_unlock(&lock);
}

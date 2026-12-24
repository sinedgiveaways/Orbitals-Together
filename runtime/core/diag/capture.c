// ORBITALS_DIAGNOSTIC=1 (orbitals.ini [diagnostics] diagnostic = 1): the settings a bug report needs, and captures on
// demand for players who test the game. Off by default: nothing here runs, and F9 does nothing.
//
// What it turns on (each one left as the player set it when the player set it): the perf trace, the log of programs
// without SPIR-V, the flight recorder (frame counters, a dump after a frame over 150 ms, no thumbnails) and the occlusion
// reports per view every 10 s. A Vulkan dump also writes occlusion.txt (each report of the frame, its view and values)
// and oqdraws.txt (the occlusion boxes' corners), with the boxes' uniform rows and the depth they were tested against. Its keys,
// in the game window (menu_sdl.cpp):
//   F9               screenshot, the flight recorder's recent frames, every guest thread's wait and call chain (the
//                    host function each one is in, and what the submission side is doing: kernel_diag.c)
//   Shift+F9         the same, and the next frame dumped by the Vulkan back end (vk_dump.c: passes, draws, images)
//   Ctrl+F9 or F7    the same as Shift+F9, only the render passes that draw with the fragment shader(s) in
//                    ORBITALS_CAPTURE_FS (16 hex digits each, comma-separated, from an earlier dump's passes.txt), with
//                    every 2D texture those draws sample, as they read it (vk_dump_rearm_inputs)
// With ORBITALS_CAPTURE_FS set (and no ORBITALS_DUMP_DRAWS of the player's), both dumps also copy the first colour
// target after each draw of a run of passes that starts with one of those shaders (vk_dump_draws.c).
// Everything goes to <game>/captures/<date-time>/ (cap-N.png and its copy at most 1280 wide cap-N-small.png,
// captures.tsv, flight/, dump-N/); the launcher's
// diagnostic zip takes the latest session's text files and screenshots (tools/prepare/diagzip.py), not the dumps: those
// hold the game's textures and shaders and are sent privately when asked for.
// The tools were written for the chapter 6 to 10 reports of 08-09/12/2026 on a diagnostic branch: F9's thread dump
// named the thread a 120 s "GameThread timed out" abort was stuck in, Shift+F9's dumps the textures behind the
// chapter 6 and 10 fixes.
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "capture.h"
#include "cfg.h"
#include "flight.h"
#include "host.h"
#include "kernel.h"
#include "nvn_api.h"
#include "vk.h"
#include "vk_exec.h"
#include "ui/menu/menu.h"
#include "platform/platform.h"

static int on = -1;
static char session[300];
static int shots;

int diag_on(void) { return on > 0; }

// The run's captures folder (session_dir), "" before diag_defaults made it or without ORBITALS_DIAGNOSTIC.
const char *diag_session_path(void) { return on > 0 ? session : ""; }

static void session_dir(void) {
    if (*session) return;
    struct tm t;
    char stamp[32];
    plat_local_time(&t);
    strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &t);
    const char *g = cfg_game_dir();
    snprintf(session, sizeof session, "%s%scaptures/%s", g && *g ? g : "", g && *g ? "/" : "", stamp);
    plat_file_mkdir_p(session);
}

// Sets ORBITALS_<name> unless the player did (names without the prefix here, so tools/run/envs.py documents each at
// its reader, not here).
static void set_default(const char *name, const char *value) {
    char full[64];
    snprintf(full, sizeof full, "ORBITALS_%s", name);
    const char *v = cfg_get(full);
    if (v && *v) {
        rt_log("diagnostic: %s=%s (set by the player)", full, v);
        return;
    }
    plat_setenv(full, value);
    rt_log("diagnostic: %s=%s", full, value);
}

void diag_defaults(void) {
    on = cfg_bool("ORBITALS_DIAGNOSTIC");   // 1: the traces and F9 captures of a bug report (this file's header)
    if (!on) return;
    // Frame counters only in the flight recorder: the GPU readback of a whole picture is F9's.
    // OCCLUSION=log: the occlusion reports per view every 10 s (vk_exec_xfer.c), for the chapter 12 scenery missing in
    // one view now and then; a player's "visible" stays.
    static const char *const def[][2] = {{"TRACE", "perf"}, {"TRACE_REFUSED", "1"}, {"FLIGHT", "1"},
                                         {"FLIGHT_SPIKE_MS", "150"}, {"FLIGHT_THUMBS", "0"}, {"OCCLUSION", "log"}};
    for (unsigned i = 0; i < sizeof def / sizeof *def; i++) set_default(def[i][0], def[i][1]);
    session_dir();
    char p[400];
    snprintf(p, sizeof p, "%s/flight", session);
    set_default("FLIGHT_DIR", p);
    // Ctrl+F9's copies after each draw: vk_dump_draws.c reads its setting once, at the first recording
    const char *fs = cfg_get("ORBITALS_CAPTURE_FS");   // fragment shader hashes (16 hex digits, comma-separated) for Ctrl+F9
    if (fs && *fs) set_default("DUMP_DRAWS", fs);
    rt_log("diagnostic: on; F9 capture, Shift+F9 with a Vulkan dump, Ctrl+F9 the passes of ORBITALS_CAPTURE_FS; to %s",
           session);
}

void capture_take(int mode) {
    if (!diag_on()) return;
    const char *fs = cfg_get("ORBITALS_CAPTURE_FS");   // diag_defaults
    if (mode == CAPTURE_SHADER && !(fs && *fs)) {
        menu_notice("Ctrl+F9 needs ORBITALS_CAPTURE_FS (a fragment shader hash)", 4);
        return;
    }
    session_dir();
    char path[400], msg[96];
    int n = shots + 1;
    const char *kind = mode == CAPTURE_SHADER ? "shader" : mode == CAPTURE_VULKAN ? "vulkan" : "light";
    if (mode != CAPTURE_LIGHT) {
        snprintf(path, sizeof path, "%s/dump-%d", session, n);
        int armed = mode == CAPTURE_SHADER ? vk_dump_rearm_inputs(path, fs) : vk_dump_rearm(path, 0, 0, 0, 0, -1, 1, NULL, 0, NULL);
        if (!armed) {
            menu_notice("The previous Vulkan capture is still being written", 3);
            return;
        }
    }
    shots = n;
    char small[400];
    snprintf(path, sizeof path, "%s/cap-%d.png", session, n);
    snprintf(small, sizeof small, "%s/cap-%d-small.png", session, n);   // the one the diagnostic zip takes
    vk_present_screen_shot_small(path, small);
    if (flight_on) flight_request();
    unsigned long long frame = __atomic_load_n(&gfx_counters.frames, __ATOMIC_RELAXED);
    rt_log("capture %d at frame %llu (%s): %s", n, frame, kind, session);
    snprintf(path, sizeof path, "%s/captures.tsv", session);
    FILE *index = fopen(path, n == 1 ? "w" : "a");
    if (index) {
        if (n == 1) fputs("capture\tframe_requested\tmode\n", index);
        fprintf(index, "%d\t%llu\t%s\n", n, frame, kind);
        fclose(index);
    }
    kern_threads_dump();   // every guest thread's wait and frames, into the log
    snprintf(msg, sizeof msg, "%s capture %d", mode == CAPTURE_SHADER ? "Shader" : mode == CAPTURE_VULKAN ? "Vulkan" : "Diagnostic", n);
    menu_notice(msg, 3);
}

// Each capture key into the log with its modifiers (SDL_Keymod), so a capture that does not come is told from a key the
// window never got: the owner's Ctrl+F9 left no trace at all (09/12/2026).
void capture_key(const char *key, unsigned mods, int mode) {
    if (!diag_on()) return;
    rt_log("capture: %s pressed (modifiers %#x): %s", key, mods,
           mode == CAPTURE_SHADER ? "shader capture" : mode == CAPTURE_VULKAN ? "Vulkan capture" : "capture");
    capture_take(mode);
}

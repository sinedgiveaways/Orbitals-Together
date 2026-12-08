// Diagnostic build (branch diag/full-capture, not for release): one run of the game gathers what the FPS and picture
// problems of each chapter need, with no line to add to orbitals.ini (owner, 05/12/2026: "je n'ai pas envie de relancer
// le jeu 50x ni de devoir ajouter ou supprimer des lignes dans orbitals.ini").
//
// diag_defaults sets these when neither orbitals.ini nor the environment does (a value the player wrote wins):
//   ORBITALS_PASS_TIMING=draw    GPU time by pass size and by shader pair, every 600 presents (vk_passtime.c)
//   ORBITALS_TRACE=perf          the frame times (main.c parse_trace)
//   ORBITALS_TRACE_REFUSED=1     the programs the translator refused, when a draw uses one (vk_exec_draw.c)
//   ORBITALS_DUMP_TEX            2D textures of the shadow maps' sizes, copied in the F9 dumps (vk_dump.c)
//   ORBITALS_FLIGHT=1, _SPIKE_MS=0, _DIR=<session>/flight   the last 600 frames' thumbnails, dumped by F9 (flight.c)
//   ORBITALS_SHADOW_LOG=1        every GPU write of a depth texture up to 1024x1024 (vk_tex_alias.c)
//   ORBITALS_PROFILE=<session>/profile.txt, _SLOW=90, _BUSY=1   the call chains of each frame over 90 ms (64 at most) (prof_win.c)
// and these over orbitals.ini, as only the environment can: ORBITALS_SUBMIT_CATCHUP=ab with ORBITALS_AB=30, submits
// that wait for their replay and GPU work and submits that do not, in turns of 30 s (nvn_api_core.c), the frame times of both in one run.
// F9 (menu_sdl.cpp) takes capture N: the next presented picture as <game>/captures/<start time>/cap-N.png and the next
// frame's passes as dump-N/ (vk_dump.c: passes.txt, images.txt, the targets as PNGs, occlusion.txt; a pass with the
// targets of the one before is listed without its images, ORBITALS_DUMP_SKIP_RUNS, so the copies last the whole frame), and a log line
// "capture N at frame F" to match the owner's notes ("F9 n°N: ...") with the log.
#include <stdio.h>
#include <time.h>

#include "cfg.h"
#include "host.h"
#include "nvn_api.h"
#include "capture.h"
#include "flight.h"
#include "vk.h"
#include "vk_exec.h"
#include "ui/menu/menu.h"
#include "platform/platform.h"

static char session[300];
static int shots;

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

void diag_defaults(void) {
    static const char *const def[][2] = {{"ORBITALS_PASS_TIMING", "draw"}, {"ORBITALS_TRACE", "perf"},
                                         {"ORBITALS_TRACE_REFUSED", "1"},
                                         // the shadow maps the lighting samples (d16 128x128 and 256x256 in the
                                         // asteroid, 05/12/2026), copied where first sampled in an F9 dump
                                         {"ORBITALS_DUMP_TEX", "64x64,128x128,256x256,512x512"},
                                         {"ORBITALS_PROFILE_SLOW", "90"}, {"ORBITALS_PROFILE_BUSY", "1"},
                                         {"ORBITALS_SHADOW_LOG", "1"},
                                         // the flight recorder: thumbnails of the last 600 presents, dumped by F9 as
                                         // by F8 (a flickering glacier in the ice cave, 08/12/2026), not on spikes
                                         {"ORBITALS_FLIGHT", "1"}, {"ORBITALS_FLIGHT_SPIKE_MS", "0"}};
    for (unsigned i = 0; i < sizeof def / sizeof *def; i++) {
        const char *v = cfg_get(def[i][0]);
        if (v && *v) {
            rt_log("diag build: %s=%s (set by the player)", def[i][0], v);
            continue;
        }
        plat_setenv(def[i][0], def[i][1]);
        rt_log("diag build: %s=%s", def[i][0], def[i][1]);
    }
    // Set over orbitals.ini (the environment wins): submits that wait for their replay and GPU work (B blocks) against
    // submits that let the game run ahead (A blocks), in blocks of 30 s of one run (ORBITALS_SUBMIT_CATCHUP,
    // nvn_api_core.c). In the ice cave the render thread spent 252 of 593 samples in that wait, and the replay sat idle
    // 28 ms of a 70 ms frame between the game's submits (owner's run of 08/12/2026, 4th build). The 3rd build's texel
    // view index and the 4th's remembered lookups stay on (3.82 -> 3.06 -> 2.17 us a draw in the heavy submissions). The occlusion A/B of the 2nd build answered (the ice cave is as slow with the game's
    // own culling): orbitals.ini's occlusion setting applies again.
    static const char *const force[][2] = {{"ORBITALS_SUBMIT_CATCHUP", "ab"}, {"ORBITALS_AB", "30"}};
    for (unsigned i = 0; i < sizeof force / sizeof *force; i++) {
        if (cfg_from_env(force[i][0])) continue;
        plat_setenv(force[i][0], force[i][1]);
        rt_log("diag build: %s=%s (over orbitals.ini)", force[i][0], force[i][1]);
    }
    if (!cfg_get("ORBITALS_FLIGHT_DIR")) {
        session_dir();
        char p[400];
        snprintf(p, sizeof p, "%s/flight", session);
        plat_setenv("ORBITALS_FLIGHT_DIR", p);
    }
    // the sampling profiler: every thread's call chains of each frame over 90 ms, for where the replay's time goes
    if (!cfg_get("ORBITALS_PROFILE")) {
        session_dir();
        char p[400];
        snprintf(p, sizeof p, "%s/profile.txt", session);
        plat_setenv("ORBITALS_PROFILE", p);
        rt_log("diag build: ORBITALS_PROFILE=%s", p);
    }
}

void capture_take(void) {
    session_dir();
    char dir[400], png[400], msg[64];
    int n = shots + 1;
    snprintf(dir, sizeof dir, "%s/dump-%d", session, n);
    if (!vk_dump_rearm(dir, 0, 0, 0, 0, -1, 1, NULL, 0, NULL)) {
        menu_notice("Capture: the previous one is still being written", 3);
        return;
    }
    shots = n;
    snprintf(png, sizeof png, "%s/cap-%d.png", session, n);
    vk_present_screen_shot(png);
    if (flight_on) flight_request();   // the 600 frames before as thumbnails (<session>/flight)
    rt_log("capture %d at frame %llu: %s", n,
           (unsigned long long)__atomic_load_n(&gfx_counters.frames, __ATOMIC_RELAXED), session);
    snprintf(msg, sizeof msg, "Capture %d", n);
    menu_notice(msg, 3);
}

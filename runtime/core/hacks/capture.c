// Diagnostic build (branch diag/full-capture, not for release): one run of the game gathers what the FPS and picture
// problems of each chapter need, with no line to add to orbitals.ini (owner, 05/12/2026: "je n'ai pas envie de relancer
// le jeu 50x ni de devoir ajouter ou supprimer des lignes dans orbitals.ini").
//
// diag_defaults sets these when neither orbitals.ini nor the environment does (a value the player wrote wins):
//   ORBITALS_PASS_TIMING=draw    GPU time by pass size and by shader pair, every 600 presents (vk_passtime.c)
//   ORBITALS_TRACE=perf          the frame times (main.c parse_trace)
//   ORBITALS_TRACE_REFUSED=1     the programs the translator refused, when a draw uses one (vk_exec_draw.c)
//   ORBITALS_OCCLUSION=log       occlusion counts every 10 s (vk_exec_xfer.c); "visible" in orbitals.ini stays
// F9 (menu_sdl.cpp) takes capture N: the next presented picture as <game>/captures/<start time>/cap-N.png and the next
// frame's passes as dump-N/ (vk_dump.c: passes.txt, images.txt, the targets as PNGs, occlusion.txt), and a log line
// "capture N at frame F" to match the owner's notes ("F9 n°N: ...") with the log.
#include <stdio.h>
#include <time.h>

#include "cfg.h"
#include "host.h"
#include "nvn_api.h"
#include "capture.h"
#include "vk.h"
#include "vk_exec.h"
#include "ui/menu/menu.h"
#include "platform/platform.h"

void diag_defaults(void) {
    static const char *const def[][2] = {{"ORBITALS_PASS_TIMING", "draw"}, {"ORBITALS_TRACE", "perf"},
                                         {"ORBITALS_TRACE_REFUSED", "1"}, {"ORBITALS_OCCLUSION", "log"}};
    for (unsigned i = 0; i < sizeof def / sizeof *def; i++) {
        const char *v = cfg_get(def[i][0]);
        if (v && *v) {
            rt_log("diag build: %s=%s (set by the player)", def[i][0], v);
            continue;
        }
        plat_setenv(def[i][0], def[i][1]);
        rt_log("diag build: %s=%s", def[i][0], def[i][1]);
    }
}

static char session[300];
static int shots;

void capture_take(void) {
    if (!*session) {
        struct tm t;
        char stamp[32];
        plat_local_time(&t);
        strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &t);
        const char *g = cfg_game_dir();
        snprintf(session, sizeof session, "%s%scaptures/%s", g && *g ? g : "", g && *g ? "/" : "", stamp);
        plat_file_mkdir_p(session);
    }
    char dir[400], png[400], msg[64];
    int n = shots + 1;
    snprintf(dir, sizeof dir, "%s/dump-%d", session, n);
    if (!vk_dump_rearm(dir, 0, 0, 0, 0, -1, 0, NULL, 0, NULL)) {
        menu_notice("Capture: the previous one is still being written", 3);
        return;
    }
    shots = n;
    snprintf(png, sizeof png, "%s/cap-%d.png", session, n);
    vk_present_screen_shot(png);
    rt_log("capture %d at frame %llu: %s", n,
           (unsigned long long)__atomic_load_n(&gfx_counters.frames, __ATOMIC_RELAXED), session);
    snprintf(msg, sizeof msg, "Capture %d", n);
    menu_notice(msg, 3);
}

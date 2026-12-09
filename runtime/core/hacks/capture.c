// The Windows diagnostic build keeps a frame-time history while playing. F9 records a screenshot and the guest
// threads; Shift+F9 also records the next Vulkan frame. The launcher bundles the latest session after the game exits.
#include <stdio.h>
#include <time.h>

#include "cfg.h"
#include "host.h"
#include "nvn_api.h"
#include "capture.h"
#include "flight.h"
#include "kernel.h"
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
    // Keep only the frame counters in the flight recorder. The GPU readback of a full picture is reserved for F9.
    static const char *const def[][2] = {{"ORBITALS_TRACE", "perf"}, {"ORBITALS_TRACE_REFUSED", "1"},
                                         {"ORBITALS_FLIGHT", "1"}, {"ORBITALS_FLIGHT_SPIKE_MS", "150"},
                                         {"ORBITALS_FLIGHT_THUMBS", "0"},
                                         {"ORBITALS_DUMP_TEX", "64x64,128x128,256x256,512x512"}};
    for (unsigned i = 0; i < sizeof def / sizeof *def; i++) {
        const char *v = cfg_get(def[i][0]);
        if (v && *v) {
            rt_log("diag build: %s=%s (set by the player)", def[i][0], v);
            continue;
        }
        plat_setenv(def[i][0], def[i][1]);
        rt_log("diag build: %s=%s", def[i][0], def[i][1]);
    }
    if (!cfg_get("ORBITALS_FLIGHT_DIR")) {
        session_dir();
        char p[400];
        snprintf(p, sizeof p, "%s/flight", session);
        plat_setenv("ORBITALS_FLIGHT_DIR", p);
    }
}

void capture_take(int mode) {
    session_dir();
    char png[400], dir[400], msg[96];
    int n = shots + 1;
    const char *kind = mode == CAPTURE_WALL_DRAWS ? "wall-draws" : mode == CAPTURE_WALL ? "wall"
                       : mode == CAPTURE_VULKAN ? "vulkan" : "light";
    if (mode != CAPTURE_LIGHT) {
        snprintf(dir, sizeof dir, "%s/dump-%d", session, n);
        // The Chapter 10 composite (09/12/2026, capture 3, pass 0488). Select by shader so moving the camera
        // or changing the number of earlier lighting passes cannot shift the requested capture to another draw.
        int armed = mode == CAPTURE_WALL_DRAWS ? vk_dump_rearm_albedo(dir)
                    : mode == CAPTURE_WALL ? vk_dump_rearm_inputs(dir, "ad9a4fa84403a692")
                    : vk_dump_rearm(dir, 0, 0, 0, 0, -1, 1, NULL, 0, NULL);
        if (!armed) {
            menu_notice("The previous Vulkan capture is still being written", 3);
            return;
        }
    }
    shots = n;
    snprintf(png, sizeof png, "%s/cap-%d.png", session, n);
    vk_present_screen_shot(png);
    if (flight_on) flight_request();
    unsigned long long frame = __atomic_load_n(&gfx_counters.frames, __ATOMIC_RELAXED);
    rt_log("capture %d at frame %llu (%s): %s", n, frame, kind, session);
    snprintf(dir, sizeof dir, "%s/captures.tsv", session);
    FILE *index = fopen(dir, n == 1 ? "w" : "a");
    if (index) {
        if (n == 1) fputs("capture\tframe_requested\tmode\n", index);
        fprintf(index, "%d\t%llu\t%s\n", n, frame, kind);
        fclose(index);
    }
    kern_threads_dump();   // every guest thread's wait and frames, into the log
    snprintf(msg, sizeof msg, mode == CAPTURE_WALL_DRAWS ? "Wall draws %d" : mode == CAPTURE_WALL ? "Wall capture %d"
             : mode == CAPTURE_VULKAN ? "Vulkan capture %d" : "Capture %d", n);
    menu_notice(msg, 3);
}

// Diagnostic build: captures the frame where something rare happened (vk_exec_xfer.c: a big occlusion box reading 0),
// logged with why; at most 6 a run, 20 s apart, so the dumps do not pile up
void capture_auto(const char *why) {
    (void)why;
    return;   // off in the light build: its trigger fired on full-screen queries and camera moves (13th build)
    static volatile int32_t n;
    static uint64_t last_ns;
    static PlatMutex lock = PLAT_MUTEX_INIT;
    uint64_t now = plat_now_ns();
    plat_mutex_lock(&lock);
    int go = n < 6 && (!last_ns || now - last_ns > 20000000000ull);
    if (go) n++, last_ns = now;
    plat_mutex_unlock(&lock);
    if (!go) return;
    rt_log("capture: automatic, %s", why);
    capture_take(CAPTURE_VULKAN);
}


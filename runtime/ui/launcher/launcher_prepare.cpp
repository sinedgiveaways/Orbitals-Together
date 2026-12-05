// orbitals-together --prepare [--source=<copy>] [--accept-nvidia-license]: the game files setup without a window, for a
// launcher that runs it for the player (RecompLauncher's "prepare" step, recomplauncher.json). The same prepare.py the
// start screen runs (launcher_setup.cpp), into the same game folder (cfg_game_dir), with its events turned into the
// lines such a launcher reads (its docs/DEVELOPERS.md, "prepare"):
//   progress <0..1> <text>        the whole setup's share done, and the step in the menu language
//   progress 1 Already built      every step was done already (each release runs the step again)
//   wrong-input game <reason>     the copy is not one the setup takes: the launcher asks for another
// and the reason last on failure, with exit code 1 (2: a bad command line). --source: the player's .nup or folder with
// exefs/ and romfs/; without it, the copy of the last setup in this folder. The shader step downloads NVIDIA's CUDA
// tools (sm86/spec/spec.py) unless they are there from an earlier setup: here only with --accept-nvidia-license, the
// launcher's tick for that licence; the start screen's setup is unchanged.
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/launcher/launcher.h"
#include "ui/launcher/launcher_setup.h"

extern "C" {
#include "cfg.h"
#include "platform/platform.h"
#include "ui_text.h"
extern const char rt_port_version[];
}

static const char *const kSteps[SETUP_STEPS] = {"check", "exefs", "romfs", "generate", "compile", "shaders", "warm",
                                               "cleanup"};
static const UiTextId kStepText[SETUP_STEPS] = {UI_LAUNCH_STEP_CHECK,    UI_LAUNCH_STEP_EXEFS,  UI_LAUNCH_STEP_ROMFS,
                                                UI_LAUNCH_STEP_GENERATE, UI_LAUNCH_STEP_COMPILE, UI_LAUNCH_STEP_SHADERS,
                                                UI_LAUNCH_STEP_WARM,     UI_LAUNCH_STEP_CLEANUP};
// Each step's share of the bar, roughly its time: the 23 GB RomFS copy, the C (generate, then 8-12 min of compile on
// a fresh setup, gamecode.py) and the shader translation take nearly all of it; check and cleanup a moment.
static const double kWeight[SETUP_STEPS] = {1, 1, 20, 15, 25, 35, 2, 1};

// The copy's codes (prepare.py's header): the launcher marks the copy wrong and lets the player pick another
static bool copy_code(const char *code) {
    return !strcmp(code, "nogame") || !strcmp(code, "encrypted") || !strcmp(code, "version") || !strcmp(code, "romfs") ||
           !strcmp(code, "source") || !strcmp(code, "moved");
}

static void line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void line(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    fflush(stdout);
}

typedef struct {
    int step;               // the step being run, -1 none
    int ran;                // steps run but check and cleanup (which always run)
    double before;          // the weight of the steps before this one
    int last_pct;           // the last progress line's percentage, -1 none
    bool done;
    char code[16], detail[512];
} Run;

static void progress(Run *r, long d, long t) {
    double all = 0;
    for (double w : kWeight) all += w;
    double in = t > 0 ? (double)d / (double)t : 0;
    if (in > 1) in = 1;
    double f = (r->before + (r->step >= 0 ? kWeight[r->step] * in : 0)) / all;
    int pct = (int)(f * 100);
    if (pct == r->last_pct) return;   // one line a percent: a 23 GB copy reports thousands of counts
    r->last_pct = pct;
    if (r->step < 0) return;
    if (t > 0) line("progress %.2f %s (%d %%)", f, menu_text(kStepText[r->step]), (int)(in * 100));
    else line("progress %.2f %s", f, menu_text(kStepText[r->step]));
}

// One event line of prepare.py
static void on_event(Run *r, char *ev) {
    char *arg = strchr(ev, ' ');
    if (arg) *arg++ = 0;
    if (!strcmp(ev, "step") || !strcmp(ev, "skip")) {
        for (int i = 0; arg && i < SETUP_STEPS; i++) {
            if (strcmp(arg, kSteps[i])) continue;
            if (r->step >= 0) r->before += kWeight[r->step];
            if (ev[1] == 'k') {   // skipped: its share counts as done
                r->before += kWeight[i];
                r->step = -1;
            } else {
                r->step = i;
                if (i != 0 && i != SETUP_STEPS - 1) r->ran++;   // check and cleanup always run: not a rebuild
                r->last_pct = -1;
                progress(r, 0, 0);
            }
        }
    } else if (!strcmp(ev, "progress") && arg) {
        long d = 0, t = 0;
        if (sscanf(arg, "%ld %ld", &d, &t) == 2) progress(r, d, t);
    } else if (!strcmp(ev, "done")) {
        r->done = true;
    } else if (!strcmp(ev, "error") && arg) {
        char *why = strchr(arg, ' ');
        if (why) *why++ = 0;
        snprintf(r->code, sizeof r->code, "%s", arg);
        snprintf(r->detail, sizeof r->detail, "%s", why ? why : "");
    }
}

static int usage(void) {
    line("usage: orbitals-together --prepare [--source=FILE.nup|DIR] [--accept-nvidia-license]");
    return 2;
}

extern "C" int launcher_prepare_main(int argc, char **argv) {
    const char *source = nullptr;
    bool accepted = false;
    for (int i = 0; i < argc; i++) {
        if (!strncmp(argv[i], "--source=", 9) && argv[i][9]) source = argv[i] + 9;
        else if (!strcmp(argv[i], "--source") && i + 1 < argc) source = argv[++i];
        else if (!strcmp(argv[i], "--accept-nvidia-license")) accepted = true;
        else return usage();
    }
    cfg_init();   // the game folder and the menu language, as the start screen's
    char exe[PLAT_PATH_MAX * 2] = "";
    if (plat_exe_path(exe, sizeof exe)) {
        char *cut = plat_last_sep(exe);
        if (cut) *cut = 0;
    }
    char python[1200], script[1200];
    if (!*exe || !setup_tool(exe, "prepare/prepare.py", python, script, sizeof python)) {
        SetupState st = {};
        snprintf(st.code, sizeof st.code, "no_setup");
        char msg[1200];
        setup_error_text(st, msg, sizeof msg);
        line("%s", msg);
        return 1;
    }
    const char *game = cfg_game_dir();
    const char *args[] = {python, "-I", script, "--game", game, "--runtime", exe, "--port", rt_port_version,
                          "--nvidia-license", accepted ? "accepted" : "ask", "--source", source, "--romfs", "copy",
                          nullptr};
    if (!source) args[11] = nullptr;   // the last setup's copy and RomFS mode
    SDL_Process *p = launcher_process(args, true);
    if (!p) {
        line("%s", SDL_GetError());
        return 1;
    }
    Run r = {-1, 0, 0, -1, false, {}, {}};
    line("progress 0 %s", menu_text(kStepText[0]));
    SDL_IOStream *out = SDL_GetProcessOutput(p);
    char buf[2048];
    size_t n = 0;
    char c;
    for (;;) {
        if (SDL_ReadIO(out, &c, 1) != 1) {   // the pipe does not block: no data yet is not the end
            if (SDL_GetIOStatus(out) != SDL_IO_STATUS_NOT_READY) break;
            SDL_Delay(20);
            continue;
        }
        if (c == '\r') continue;
        if (c != '\n') {
            if (n + 1 < sizeof buf) buf[n++] = c;
            continue;
        }
        buf[n] = 0, n = 0;
        on_event(&r, buf);
    }
    int code = -1;
    SDL_WaitProcess(p, true, &code);
    SDL_DestroyProcess(p);
    // As the start screen: done only on prepare.py's "done" with no error (on Windows SDL gives no exit code for a
    // background child, launcher_setup.cpp reader)
    if (r.done && !r.code[0]) {
        // prepare.py writes this last, only when every step is done: not when some shaders did not compile (they are
        // tried again at the next setup), and a launcher that lists it in "done" would not take the folder for ready
        char complete[PLAT_PATH_MAX * 2 + 32];
        snprintf(complete, sizeof complete, "%s/setup-complete", cfg_game_dir());
        if (!plat_file_exists(complete)) {
            line("The setup's log: %s/logs/setup.log", cfg_game_dir());
            line("%s", "The setup did not finish: some of the game's shaders did not compile. Press Set Up again to try them again.");
            return 1;
        }
        if (!r.ran) line("progress 1 Already built");
        else line("progress 1 %s", menu_text(UI_LAUNCH_STEP_CLEANUP));
        return 0;
    }
    SetupState st = {};
    snprintf(st.code, sizeof st.code, "%s", r.code[0] ? r.code : "stopped");
    snprintf(st.error, sizeof st.error, "%s", r.detail);
    char msg[1200];
    if (!strcmp(st.code, "license"))
        snprintf(msg, sizeof msg, "%s", "The shader step needs NVIDIA's CUDA tools (nvdisasm and ptxas, about 130 MB), "
                                        "downloaded from NVIDIA under its licence. Tick it on the setup screen, then "
                                        "press Set Up again.");
    else setup_error_text(st, msg, sizeof msg);
    line("The setup's log: %s/logs/setup.log", game);
    if (copy_code(st.code)) line("wrong-input game %s", msg);
    line("%s", msg);
    return 1;
}

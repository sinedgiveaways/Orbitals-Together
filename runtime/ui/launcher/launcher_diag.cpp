// The diagnostic zip (launcher_diag.h): tools/prepare/diagzip.py in the package's Python, its last line read by a thread
// of ours, as launcher_lastrun.cpp reads lastrun.py. The script only reads the game folder and the machine.
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/launcher/launcher_diag.h"
#include "ui/launcher/launcher_setup.h"

extern "C" {
void rt_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
extern const char rt_port_version[];
}

static SDL_Mutex *g_lock;
static DiagState g_state;
static SDL_Process *g_proc;

// The script's last line: "done <zip>" or "error <why>"
static void on_line(const char *line) {
    SDL_LockMutex(g_lock);
    g_state.running = 0;
    if (!strncmp(line, "done ", 5)) {
        g_state.finished = 1;
        snprintf(g_state.path, sizeof g_state.path, "%s", line + 5);
    } else {
        g_state.finished = -1;
        snprintf(g_state.error, sizeof g_state.error, "%s", !strncmp(line, "error ", 6) ? line + 6 : "the script ended without a result");
    }
    SDL_UnlockMutex(g_lock);
    rt_log("launcher: diagnostic zip: %s", *line ? line : "(nothing)");
}

static int SDLCALL reader(void *) {
    size_t n = 0;
    char *out = (char *)SDL_ReadProcess(g_proc, &n, nullptr);   // a few lines at most: waits for the script to end
    char last[1200] = "";
    if (out) {
        // the last non-empty line; the script prints only that one, a failure of Python itself prints more
        for (char *p = out, *next; *p; p = next) {
            next = strpbrk(p, "\r\n");
            if (next) *next++ = 0;
            else next = p + strlen(p);
            if (*p) snprintf(last, sizeof last, "%s", p);
        }
        SDL_free(out);
    }
    SDL_DestroyProcess(g_proc);
    g_proc = nullptr;
    on_line(last);
    return 0;
}

void diag_start(const char *exe_dir, const char *game_dir) {
    if (!g_lock) g_lock = SDL_CreateMutex();
    SDL_LockMutex(g_lock);
    bool busy = g_state.running;
    SDL_UnlockMutex(g_lock);
    char python[1200], script[1200];
    if (busy || !game_dir || !*game_dir || !setup_tool(exe_dir, "prepare/diagzip.py", python, script, sizeof python)) return;
    const char *args[] = {python, "-I", script, "--game", game_dir, "--version", rt_port_version, "--captures", nullptr};
    SDL_LockMutex(g_lock);
    g_state = DiagState{};
    g_state.running = 1;
    SDL_UnlockMutex(g_lock);
    g_proc = launcher_process(args, true);
    if (!g_proc) {
        SDL_LockMutex(g_lock);
        g_state.running = 0;
        g_state.finished = -1;
        snprintf(g_state.error, sizeof g_state.error, "%s", SDL_GetError());
        SDL_UnlockMutex(g_lock);
        rt_log("launcher: cannot make the diagnostic zip: %s", SDL_GetError());
        return;
    }
    SDL_DetachThread(SDL_CreateThread(reader, "diagzip", nullptr));
}

DiagState diag_state(void) {
    if (!g_lock) return g_state;
    SDL_LockMutex(g_lock);
    DiagState s = g_state;
    SDL_UnlockMutex(g_lock);
    return s;
}

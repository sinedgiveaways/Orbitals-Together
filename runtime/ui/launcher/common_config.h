// Orbitals Together's settings for the files it shares with MKW Together (sinedgiveaways/bibliotheque-commune, copied
// by tools/common/sync.py: launcher_look, launcher_lastrun, launcher_players, launcher_setup). The library's
// launcher/README.md lists each name. Not shared: each project writes its own. The shared launcher_setup.h includes
// this file, so it declares what Orbitals alone has beside it.
#pragma once
#include <stddef.h>

#include <SDL3/SDL.h>

#define COMMON_KEY(name) "ORBITALS_" name   // orbitals.ini's settings and the test hooks' environment variables
#define COMMON_LOOK_ROWS_TAIL               // OptLook has no field of its own here
#define common_proc_spawn launcher_process
#define common_proc_read SDL_ReadProcess
#define common_proc_wait SDL_WaitProcess
// Each profile's saves under the Profiles page's list (launcher_saves.cpp)
#include "ui/launcher/launcher_saves.h"
#define COMMON_PLAYER_SAVES(scale, i, name, dir, open) launcher_saves_section(scale, i, name, dir, open)

// SDL_CreateProcess(args, pipe) for the launcher's Python tools, without a console window on Windows: Python is a
// console program and the launcher has no console, so each tool opened a black window that closed at once (the owner's
// video of 27/11/2026: two at the start screen, lastrun.py and update.py). pipe: stdin and stdout to us, as
// SDL_CreateProcess; else the child inherits our standard handles.
SDL_Process *launcher_process(const char *const *args, bool pipe);   // launcher_process.cpp
// Why a setup failed, in the menu language (launcher.cpp): its code's text with the detail in it. SetupState from the
// shared launcher_setup.h, which includes this file at its end: either one first, #pragma once ends the loop.
#include "ui/launcher/launcher_setup.h"
void setup_error_text(const SetupState &st, char *out, size_t cap);

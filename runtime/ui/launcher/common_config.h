// Orbitals Together's settings for the files it shares with MKW Together (sinedgiveaways/bibliotheque-commune, copied
// by tools/common/sync.py: launcher_look, launcher_lastrun, launcher_players). The library's launcher/README.md lists
// each name. Not shared: each project writes its own.
#pragma once
#include <SDL3/SDL.h>

#include "ui/launcher/launcher_saves.h"
#include "ui/launcher/launcher_setup.h"   // launcher_process

#define COMMON_KEY(name) "ORBITALS_" name   // orbitals.ini's settings and the test hooks' environment variables
#define COMMON_LOOK_ROWS_TAIL               // OptLook has no field of its own here
#define common_proc_spawn launcher_process
#define common_proc_read SDL_ReadProcess
// Each profile's saves under the Profiles page's list (launcher_saves.cpp)
#define COMMON_PLAYER_SAVES(scale, i, name, dir, open) launcher_saves_section(scale, i, name, dir, open)

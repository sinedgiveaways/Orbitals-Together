// The diagnostic zip (ui/launcher/launcher_diag.cpp): tools/prepare/diagzip.py in the package's Python makes one zip of
// the logs, the settings and the machine's facts for the player to send with a report. The Game files page has its
// button; it reads the game folder and writes the zip in <game>/diagnostic/, and sends nothing.
#pragma once

typedef struct {
    int running;        // the script is working
    int finished;       // 1 the zip is made, -1 it failed, 0 none yet
    char path[1100];    // finished 1: the zip's full path
    char error[300];    // finished -1: why
} DiagState;

void diag_start(const char *exe_dir, const char *game_dir);   // does nothing while one runs or without the package's tools
DiagState diag_state(void);                                    // a copy, any time

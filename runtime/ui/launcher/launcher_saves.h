// The Profiles page's save section (ui/launcher/launcher_saves.cpp): open the player's folder, restore one of the saves
// the game keeps (sdk/fs/fs_host.c save-backup, save_restore).
#pragma once

void launcher_saves_section(float scale, const char *player_dir);   // inside the page's body, under the players

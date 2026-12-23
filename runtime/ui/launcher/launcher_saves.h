// The Profiles page's save sections (ui/launcher/launcher_saves.cpp): open a player's folder, restore one of the saves
// the game keeps (sdk/fs/fs_host.c save-backup, save_restore).
#pragma once

// One profile's section, row its place in the list (its cache), name its name, dir its folder; open: shown unfolded
// when the page appears (the profile that plays next).
void launcher_saves_section(float scale, int row, const char *name, const char *dir, int open);

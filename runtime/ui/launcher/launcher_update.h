// The start screen's update (ui/launcher/launcher_update.cpp): GitHub's latest published release, offered at start,
// downloaded by tools/prepare/update.py with the package's Python, then put in place here and the program started
// again, which sets up again only what changed (prepare.py without --source).
#pragma once

enum UpdatePhase { UPDATE_IDLE, UPDATE_CHECKING, UPDATE_OFFER, UPDATE_FETCHING, UPDATE_READY, UPDATE_FAILED };

typedef struct {
    int phase;                // UpdatePhase
    char tag[96];             // the release offered, as "v0.1.5"
    long long bytes;          // its package's size
    long long done, total;    // of the download
    char path[1200];          // UPDATE_READY: the AppImage (Linux) or the package's folder (Windows)
    char error[512];          // UPDATE_FAILED: why
    char notes[3000];         // UPDATE_OFFER: what it changes (update.py's "notes", lines split on '\n'), or ""
} UpdateState;

// RECOMPLAUNCHER=1: started by RecompLauncher, which installs and updates our releases itself. Nothing here checks,
// downloads or replaces files then: a self-update would replace files under it and break its version tracking (its
// docs/DEVELOPERS.md, "Not allowed").
int update_by_recomplauncher(void);
void update_check_start(const char *exe_dir);   // at start: nothing unless ORBITALS_UPDATE_CHECK and a packaged install
void update_fetch_start(const char *exe_dir);   // the offered release, once UPDATE_OFFER
UpdateState update_state(void);                 // a copy, any time
// The test channel (ORBITALS_UPDATE_TEST, Windows, not under RecompLauncher): the maintainer's test builds are offered
// too, with a key that reads their private repository (update.py). The key is kept encrypted next to the program.
enum { TEST_KEY_UNKNOWN, TEST_KEY_OK, TEST_KEY_REFUSED };
int update_test_key_saved(void);            // 1: a key is saved for this Windows account
int update_test_key_set(const char *token); // 1: a GitHub token's shape, saved; 0: not a token or not saved
void update_test_key_forget(void);
int update_test_key_status(void);           // TEST_KEY_*: what the last check said of it
// UPDATE_READY: the new files in place of the old ones (renamed to *.old, removed at the next start). 1: done, start the
// program again with update_relaunch once the window is gone; 0: nothing changed, the error is in the state.
int update_apply(const char *exe_dir);
void update_relaunch(const char *exe_dir);   // the new program; on Linux this process becomes it
// At start: 1 when the previous run installed an update (its mark next to the program, removed here); the files it
// left are removed in the background. The tag installed goes to tag.
int update_just_installed(const char *exe_dir, char *tag, unsigned cap);

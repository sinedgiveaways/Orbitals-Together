// ORBITALS_DIAGNOSTIC: the settings a bug report needs and captures on F9 (capture.c).
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void diag_defaults(void);   // main.c, after mem_init (which reads orbitals.ini) and before anything reads the settings
int diag_on(void);          // ORBITALS_DIAGNOSTIC=1, after diag_defaults
const char *diag_session_path(void);   // that run's captures folder, "" without it
enum { CAPTURE_LIGHT, CAPTURE_VULKAN, CAPTURE_SHADER };
void capture_take(int mode);   // window thread: F9, Shift+F9, Ctrl+F9 (or F7); nothing without ORBITALS_DIAGNOSTIC
void capture_key(const char *key, unsigned mods, int mode);   // the key press logged, then capture_take

#ifdef __cplusplus
}
#endif

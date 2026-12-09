// Diagnostic build: frame-time history and captures on demand (capture.c).
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void diag_defaults(void);   // main.c, after mem_init (which reads orbitals.ini) and before anything reads the settings
enum { CAPTURE_LIGHT, CAPTURE_VULKAN, CAPTURE_WALL };
void capture_take(int mode);   // window thread (F9, Shift+F9, Ctrl+F9)
void capture_auto(const char *why);   // any thread: capture_take without F9, at most 6 a run and one per 20 s

#ifdef __cplusplus
}
#endif

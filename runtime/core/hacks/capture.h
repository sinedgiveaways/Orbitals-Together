// Diagnostic build: every diagnostic on by default and F9 to capture the picture (capture.c).
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void diag_defaults(void);   // main.c, after mem_init (which reads orbitals.ini) and before anything reads the settings
void capture_take(void);    // window thread (F9): a screenshot and a dump of the next frame under <game>/captures/
void capture_auto(const char *why);   // any thread: capture_take without F9, at most 6 a run and one per 20 s

#ifdef __cplusplus
}
#endif

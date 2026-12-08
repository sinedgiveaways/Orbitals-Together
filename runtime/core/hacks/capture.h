// Diagnostic build: every diagnostic on by default and F9 to capture the picture (capture.c).
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void diag_defaults(void);   // main.c, after mem_init (which reads orbitals.ini) and before anything reads the settings
void capture_take(void);    // window thread (F9): a screenshot and a dump of the next frame under <game>/captures/

#ifdef __cplusplus
}
#endif

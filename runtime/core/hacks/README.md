# runtime/core/hacks

Development helpers the console does not have, with no setting for the player. The turbo (`ORBITALS_TURBO`,
`ORBITALS_TURBO_SPEED`, F2), the fixed seed (`ORBITALS_SEED`) and the freeze keys (`ORBITALS_FREEZE_KEYS`, F3/F4) were
removed on 27/11/2026 with the "Hacks" tab: they were of no use for Orbitals.

| File | What it is |
|---|---|
| `hacks.h` | The helpers' interface |
| `freeze.c` | Freeze from the control pipe only (`ctl.sh NAME pause`, `step [N]`, `resume`): the game thread waits in its present |
| `zone.c`, `zone.h` | Testing: a zone loaded straight away (F1 menu, Level tab, or the control pipe's `zone NAME`): the game's `LoadCheckpointWithTransition` called from the GameThread's next polling SDK call (`cpu/hostfn.c` asks while a zone waits); the addresses are those of the 1.x executable, checked before the call; from the game's menus the chapter is written into the save and `zone_present` (the game's present) waits for the Continue's game before the chapter's own load |
| `capture.c`, `capture.h` | Diagnostic build only (branch `diag/full-capture`), light since the 14th build: frame times and draw counts (`ORBITALS_TRACE=perf`) and the flight recorder unless `orbitals.ini` sets them; F9 writes a screenshot, the flight recorder's thumbnails and every guest thread's wait and frames (`kern_threads_dump`) |

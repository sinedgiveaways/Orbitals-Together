# runtime/core/hacks

Development helpers the console does not have, with no setting for the player. The turbo (`ORBITALS_TURBO`,
`ORBITALS_TURBO_SPEED`, F2), the fixed seed (`ORBITALS_SEED`) and the freeze keys (`ORBITALS_FREEZE_KEYS`, F3/F4) were
removed on 27/11/2026 with the "Hacks" tab: they were of no use for Orbitals.

| File | What it is |
|---|---|
| `hacks.h` | The helpers' interface |
| `freeze.c` | Freeze from the control pipe only (`ctl.sh NAME pause`, `step [N]`, `resume`): the game thread waits in its present |
| `zone.c`, `zone.h` | Testing: a zone loaded straight away (F1 menu, Level tab, or the control pipe's `zone NAME`): the game's `LoadCheckpointWithTransition` called from the GameThread's next polling SDK call (`cpu/hostfn.c` asks while a zone waits); the addresses are those of the 1.x executable, checked before the call; from the game's menus the chapter is written into the save and `zone_present` (the game's present) waits for the Continue's game before the chapter's own load |
| `capture.c`, `capture.h` | Diagnostic build only (branch `diag/full-capture`): pass timing by shader, perf trace, refused programs, shadow-map-sized texture copies and the sampling profiler of slow frames on unless `orbitals.ini` sets them; depth texture write log (`ORBITALS_SHADOW_LOG`); the flight recorder's thumbnails dumped by F9; the game's occlusion culling logged (`ORBITALS_OCCLUSION=log`), F9 dumps keeping the depth each view's occlusion boxes are tested against (raw floats beside the PNG), and an automatic capture when a big occlusion box reads 0 (`capture_auto`), F9 dumps with uniform rows and the occlusion boxes' corners (`oqdraws.txt`) over `orbitals.ini`; depth textures sharing an address (`depthalias:`) and GPU writes of large 3D textures (`tex3dlog:`) logged over `orbitals.ini`; F9 writes a screenshot and a dump of the next frame (with `occlusion.txt`) to `<game>/captures/<start time>/` |

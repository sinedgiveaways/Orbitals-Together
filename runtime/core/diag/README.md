# runtime/core/diag

Diagnostics: flight recorder, counters and profiling, RenderDoc, game phases and the census of SDK calls.

| File | What it is |
|---|---|
| `flight.c`, `flight.h`, `perf.c`, `prof*`, `perfmon.*`, `rdoc.c` | Diagnostics: flight recorder, counters, profiling, RenderDoc |
| `capture.c`, `capture.h` | `ORBITALS_DIAGNOSTIC=1` (`diagnostic = 1`, the menu's Advanced tab): the traces a bug report needs and the F9 (screenshot, flight recorder, thread dump), Shift+F9 (and a Vulkan dump) and Ctrl+F9 or F7 (the passes of `ORBITALS_CAPTURE_FS` and their inputs) captures, to `captures/<date-time>/` ([docs/diagnostic-mode.md](../../../docs/diagnostic-mode.md)) |
| `impcensus.c` | `ORBITALS_IMPORT_CENSUS=<file>`: which SDK functions the game code calls during the run, how many times and from which frame, through the function-entry hook of the lifted code (`fnprof_hit`); read by `tools/analisis/sdk_gaps.py --census` |

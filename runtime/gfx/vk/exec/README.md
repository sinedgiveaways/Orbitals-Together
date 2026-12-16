# runtime/gfx/vk/exec

Replay of each submit (operations recorded by the front end, `../../nvn/`) into a command buffer: passes, copies, draws
and dispatches, descriptors, and their parallel recording.

| File | What it is |
|---|---|
| `vk_exec.h`, `vk_exec.c`, `vk_exec_internal.h` | Replay of a submit: state, passes and barriers, and the operation loop; the internal header is what it shares with `vk_exec_rt.c` and `vk_exec_clear.c` |
| `vk_exec_rt.c` | Each submit's render targets, their views (freed with the submit) and which targets the last frames drew |
| `vk_exec_clear.c` | Colour and depth-stencil clears, as an image clear or inside a pass; layers cleared ahead (`ORBITALS_DEPTH_CLEAR_ALL`) |
| `vk_exec_draw.c`, `vk_draw_internal.h` | Draws: program to shaders, feedback loops and the setup of each draw (pass, pipeline, state); the header is what the `vk_exec_*` parts of the draw replay share |
| `vk_exec_ops.c` | Draw, dispatch and bind operations (`vk_exec_op_draw`, `vk_exec_bind_state`) |
| `vk_exec_xbind.c` | `ORBITALS_BIND_XF=check\|use` (a measurement for the draw cache): a draw's descriptors kept across frames by their inputs; `check` counts hits, `use` gives the ceiling of the saving |
| `vk_exec_bind.c` | Descriptor sets of each draw or dispatch, with their memos and skipping of repeats (`ORBITALS_BIND_SKIP`) |
| `vk_exec_cb.c` | About the command buffer being recorded: transient memory, descriptor pools and ranges the GPU writes, and fixed state, vertex buffers and feedback barriers |
| `vk_exec_view.c` | Stand-ins for what is not bound (zeros, 1x1 image, sampler) and image views of textures |
| `vk_exec_ubuf.c` | Constant bank c0, the submit's UBO updates and addresses read from uniform blocks |
| `vk_exec_dstat.c` | Draw replay diagnostics: at a device loss, the driver's fault report (`VK_EXT_device_fault`: address and kind on RADV) and the last programs, `ORBITALS_IND_TRACE`, `ORBITALS_BIND_STATS`, time per stage |
| `vk_exec_dcache.c` | `ORBITALS_DRAW_CACHE`: descriptor sets kept across frames by their contents, with dynamic-offset UBOs; and the probe that measured its hit rate (`ORBITALS_DRAW_CACHE_PROBE`) |
| `vk_exec_reuse.c`, `vk_reuse.h` | `ORBITALS_REUSE=1\|check\|ab` (with `ORBITALS_DRAW_CACHE=1`): a draw equal to one of an earlier submit (program, order, fixed state and its inputs) takes its stored packets instead of being redone; `check` redoes them too and compares |
| `vk_exec_xfer.c` | Copies, texture clears, events, counters and conditional rendering |
| `vk_exec_par.c` | `ORBITALS_REPLAY_PAR`: a submit recorded in chunks on several threads after a light walk that tracks the state (`ORBITALS_REPLAY_WALK` measures it) |
| `vk_mesh_cs.c` | Task/mesh as compute without mesh shaders: VRAM buffers per submit, compaction pipeline and whether a draw takes that path (`ORBITALS_MESH_COMPUTE`) |
| `vk_ind_read.c` | Diagnostics `ORBITALS_IND_READ` (indirect arguments the GPU used, copied at the end of each pass; with a VS list, `indw:` lines name the dispatches, draws, copies and clears that wrote absurd arguments) and `ORBITALS_IND_BARRIER` (their barriers without copies) |

### Occlusion capacity measurement

On the test branch, `ORBITALS_OQ_LARGE=1` raises the query pool from 4096 to 16384 slots.
Use `ORBITALS_OQ_LARGE=ab` with `ORBITALS_AB=30` to alternate logical capacities on a single pool.
Keep `ORBITALS_WB_MIRROR` fixed. With `ORBITALS_TRACE=perf` and `ORBITALS_OCCLUSION=log`, compare
complete A and B windows, lost reports, frame intervals and both views at the same checkpoint.
A failed large allocation falls back to mode 0. Discard such a run and any window spanning a mode change.

`ORBITALS_OQ_BATCH=ab` tests grouped completion of consecutive zero- or one-query segments sharing a fence.
A uses individual callbacks. B reads adjacent queries together, with the original reset and report order.
Dump frames and multi-query segments use the individual path. Keep the capacity fixed while comparing.

`ORBITALS_PIPE_RECENT=ab` tests 16 recent pipeline states per recording thread within a command buffer.
A keeps the normal last-state memo. B checks a direct-mapped slot after a miss, comparing the entire state.
With `TRACE=perf` the counters cover each 100,000 probes per thread. The default is off.

### Parallel chunk measurements

`ORBITALS_PAR_FINE=ab` halves the parallel planner's target draw count in B blocks.
`ORBITALS_PAR_PARTS=1` with TRACE=perf, TRACE_TL=1 and SYNC_SPAN=1 samples fences divisible
by 13. Each par-chunk line gives fence, target, zero-based index, count, exclusive group end,
draws seen, dispatches, passes, 1920×1080 passes, summed pass area, ready and split-return ns.
Each par-gpu line gives fence and calibrated start/end ns. A memory prologue is logged
immediately after its main interval but starts earlier on the GPU. Separate those adjacent
inversions before matching groups in order, followed by the last command buffer. Reject
missing, ambiguous or extra pairs. Intervals can overlap. A group
includes the replay buffer preceding its chunks. Split return is not the driver submission time.

`ORBITALS_PAR_KEEP_RT=ab` tests retaining an open pass across an empty target bind
immediately followed in the same chunk by a byte-identical restore. No feedback layouts,
no intervening operations. Off by default. Check for implicit ordering dependencies before
enabling outside diagnostics. Sampled par-target lines give fence, chunk, B flag, adjacent
pairs, empty first binds, identical restores, retained passes and ends by target, barrier
and other commands. Only chunks with pairs or at least 20 passes are printed.

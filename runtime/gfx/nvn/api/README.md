# runtime/gfx/nvn/api

The `nvn*` functions the game calls: device, queues, pools, buffers, syncs and objects; command buffers are recorded as
operation logs for the back end (`../../vk/`).

| File | What it is |
|---|---|
| `nvn_api.h`, `nvn_api_core.c` | Device, queue, memory pools, buffers, syncs and events |
| `nvn_api_obj.c` | Descriptor pools, textures, samplers, programs, windows and state objects |
| `nvn_api_cmd.c`, `nvn_cmd_internal.h` | Command buffers: recording as operation logs and binds deferred to submit; the header, the shared recording helpers |
| `nvn_api_state.c` | The draw state commands (targets, binds, states), recorded as `nvn_obj.h` loads |
| `nvn_qorder.c` | The work of the game's two queues ordered by their event waits (`ORBITALS_QUEUE_WAITS`, off: census); submits held in place in the replay queue |
| `nvn_ext.c` | Functions that only report saved state, debug metadata and hints |
| `nvn_obj.h`, `nvn_hmap.h`, `nvn_pool_index.h` | Object and record formats; the replay's hash table and pools sorted by address |

With `ORBITALS_TRACE=perf` and `ORBITALS_SYNC_SPAN=1`, one in ten present intervals logs the kind, present index,
thread, fence and three times in ns (entry, start of the catch-up wait, exit). The present marker precedes
the actual present. SyncWaits starting or ending in a sample are included. Clip to the interval and take the union
of overlapping waits. Sampled frames include logging overhead. This trace is for diagnosis only.

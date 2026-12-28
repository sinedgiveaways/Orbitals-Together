# tests

Tests that need neither the game nor a GPU, run by the CI on Linux (`.github/workflows/tests.yml`). The back
end's regression test runs over captures instead (`tools/test/`).

| File | What it checks |
|---|---|
| `test_internet_helper.py` | `internet/game-peer.cjs` end to end on Linux: two real helpers paired through the launcher's protocol (`run_ui.cjs`) and through the public games on a Nostr relay on loopback (`run_public.cjs`: name, password, another version kept out, the game gone from the list once paired), each starting the guest fixture as the game; skipped without node-datachannel and @noble/curves (`ORBITALS_TEST_NODE_PATH`) |
| `test_common_sync.py` | `tools/common/sync.py`: the files shared with MKW Together match their lock, a sync copies and locks them, a hand edit or a missing file fails, CRLF line ends are no change, a library with uncommitted changes is refused |
| `test_setup.py` | The setup's command lines and files from folders with spaces and accents: the compiler's path on its way to the shader step (issue #29), the resume without `--source` after an update, the update's version order and its clean-up of `*.old` files, the update that regenerates the code cleanup removed, NVIDIA's downloads fetched again when they arrive damaged (issue #207), and setup tools, unpacking and warm-up when the installation is separate from the launcher, including symlink/junction aliases of long installation paths and response-file paths with spaces, quotes and backslashes for Clang, Zig and lld-link |
| `test_game_dir.py` | Installation selection and persistence, relative paths, UTF-8 length boundaries, trailing whitespace and quotes, environment overrides, settings saved in the chosen folder, library readiness before memory initialization, recovery from failed or invalid saved selections, and log-folder discovery with launcher fallbacks and active log destinations (`c/t_game_dir.c`, POSIX harness) |
| `test_game_dir_windows.py` | The actual Windows selector compiled with Clang/MinGW, run natively or under Wine: UTF-16 root limits with room for derived filenames, ASCII/BMP/supplementary characters, prepared DLL discovery, rejection before persistence, relative-prefix counting and recovery from invalid saved paths (`c/t_game_dir.c`; skipped when the toolchain or runner is absent) |
| `test_issues.py` | The issue moderation's reading of a report (`tools/github/classify.py`): the release from the form, RecompLauncher's report or the prose, the GPU without the CPU's vendor, empty reports, logs, known errors and their regressions, which maintainer replies close an issue and which player replies reopen it |
| `test_flow.py` | Shapes of control flow ptxas leaves that the translator must structure as the branch graph runs them (`sm86/translate/flow.py`, checked with `flow_sim`): a jump into a tail that an if / else shares |
| `test_flow_flags.py` | `sm86/translate/flow_flags.py`: crossing branches that `flow.py` cannot nest go to the flag form and run as the branch graph does; a loop with a continue, a break and a nested loop; overlapping loops and a jump into a loop body are refused; random graphs; the block-index form runs as the flags do |
| `test_call_jumps.py` | `sm86/translate/glsl/subroutines.py calls`: the CALL/RET pairs that fit are copied into their calls, and a CALL used as a jump (`@!P0 CALL stub; BRA back`, cs d5a7447d…, issue #25) keeps the jump instead of leaving the whole program a `switch (pc)` |
| `test_update_channel.py` | `tools/prepare/update.py`'s test channel: which release a build is offered (a newer test build, never this one or an older one, a newer final release, the one published last of the two) and that the key read from stdin is not printed |
| `test_update_notes.py` | `tools/prepare/update.py notes_summary`: the launcher's short "what it changes" from a release's notes (summary, change titles, a test build's one line, the length cap) |
| `test_pace_trim.py` | The present pacer's trim (`nvn_api_obj.c` `pace`, `ORBITALS_PACE_TRIM`): a wait before the present slot that stays frame after frame goes within about a second, never under 3 ms; off, or a short wait, nothing changes |
| `test_check_names.py` | `tools/build/check_names.py`: the sister game's title and address in the F1 menu's Together tab pass, every other spelling of the old names still counts |
| `test_ui_text.py` | The menu's text catalogs (`i18n/`): the English template has every id of `ui_text.h`, each `.po` is up to date with it, and each translation keeps the English's printf conversions in order (a swapped `%s`/`%d` would make printf read the wrong argument) |
| `test_switch2.py` | The Switch 2 controllers' Bluetooth LE protocol (`runtime/input/switch2_proto.h`): mkw-neo's test (`c/t_switch2.c`, reports recorded from real Joy-Con 2s) built against our copy |
| `test_mods.py` | Code patches shipped by mods (`recomp/patches.py` `load_mods`): a mod with spans only, two mods on one address stop the generate, no `mods/` folder leaves the table as it was |
| `test_record_subtable_guard.py` | The two Orbitals null sub-table guards of `recomp/patches-v1.txt` (`rec-null-guard`, `rec-null-guard-vector`): their instruction words, and that a valid base passes untouched while a null one becomes the zero page |
| `test_iostore.py` | `tools/shaders/iostore.py` on a made-up Unreal shader library: its arrays, a shader's record in its group (code before the control section) and the program key as the runtime computes it |
| `test_cfg.py` | Every setting the in-game menu writes to `orbitals.ini` is a key `runtime/core/base/cfg.c` reads back (#168: `HDR` was dropped as unknown) |
| `test_defaults.py` | The memory caps a player gets with nothing set (`runtime/gfx/vk/device/vk_defaults.c`), built alone and checked on the GPUs players reported: the Radeon 660M keeps its measured caps, a large discrete GPU is not held to them (issue #31) |
| `test_shared_fence.py` | `sm86/translate/glsl/shared_fence.py`: where the implicit shared-memory fences go along the control flow |
| `test_uldc_guard.py` | `sm86/translate/glsl/mem.py` `uldc` and `tex.py` `tex_key`: the texture a TEX takes from a handle a guarded ULDC (`@UP4 ULDC`) loaded: that of a TEX whose guard is a copy of UP4; an unguarded TEX takes it too, also where UP4 is false (a known issue, pinned; the refusal it should get is an `xfail`) |
| `test_handle_flow.py` | `sm86/translate/glsl/handle_flow.py`: the texture handle by reaching definitions through the branches (one constant-bank texture and floats translates; a zero, a load, a computed value or a computed jump stays refused) |
| `test_sts_subword.py` | `sm86/translate/glsl/mem.py` `shared_mem`: the compare-and-swap loop of an STS of 8 or 16 bits, run as Python by threads that each store a half of one word: both halves stay |
| `test_txq_type.py` | `sm86/translate/glsl/tex.py` `txq_type` and `head.py`: TXQ TEX_HEADER_TEXTURE_TYPE answers the texture's sample count (guessed multisample, corrected by a later TEX/TLD; `txqms_` answers 1 where the type is not 2DMS), an unknown query stays refused |
| `test_vs_layer.py` | `sm86/translate/glsl/mem.py` `attr_word`: a vertex program's AST of the layer (a[0x64]) and viewport index (a[0x68]) writes gl_Layer/gl_ViewportIndex; a fragment or task program stays refused |
| `test_discover.py` | Function discovery (`recomp/gen.py` `discover`) on made-up words: an ADR followed by a tail call names the function after the padding (`main+0x452f240`, 29/11/2026), a jump-table ADR is still no start |

Usage: `uv run pytest tests`

`test_native_prompts.py`: build/signature guards and generated native prompt wrappers.
`c/native_prompts_test.c`: synthetic Unreal asset fixtures exercising actual native prompt code and the real glyph renderer.

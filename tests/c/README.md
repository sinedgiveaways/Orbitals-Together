# tests/c

C sources the Python tests next door build with the compiler at hand and run.

| File | Built by | What it checks |
|---|---|---|
| `t_switch2.c` | `test_switch2.py` | The Switch 2 controllers' protocol (`runtime/input/switch2_proto.h`): from seedds/mkw-neo (MIT), with reports and replies recorded from a left and a right Joy-Con 2 |
| `t_game_dir.c` | `test_game_dir.py`, `test_game_dir_windows.py` | Settings, installation discovery and log-folder discovery with real files and single-thread platform stubs; Windows uses UTF-16 file APIs and UTF-8 conversion through `wmain`; no game, SDL or GPU |
| `native_prompts_test.c` | by hand: `cc -std=gnu11 -O2 -UNDEBUG -Iruntime -I<each runtime header folder> tests/c/native_prompts_test.c runtime/ui/glyphs/glyphs.c runtime/ui/glyphs/glyph_draw.c -lm`, then `./a.out runtime/ui/fonts/Roboto-Medium.ttf icons.rgba` (needs clang 17 or later for `runtime/cpu`'s builtins) | The game's native prompt wrappers (`runtime/ui/glyphs/native_prompts.c`) on made-up Unreal icon maps: both entry points, three controller families, two layouts, remapped buttons, trigger axes, stick axes, player 2's own gamepad through the owning local player's ControllerId, and every refusal keeping the game's icon. Its checks are `assert`s, so never with `NDEBUG` |

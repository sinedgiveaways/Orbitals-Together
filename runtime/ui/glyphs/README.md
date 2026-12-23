# runtime/ui/glyphs

Button icons matching the controller: in the game's icon sheet and in the menu.

| File | What it is |
|---|---|
| `glyphs.c`, `glyphs.h` | Button icons matching the controller: the game's icon sheet (PicFont, 40 cells) is redrawn on upload with Xbox, PlayStation or keyboard and mouse buttons, following the bindings; `ORBITALS_BUTTON_ICONS` (auto from the last device). `ORBITALS_GLYPH_DUMP=<dir>` dumps the sheet |
| `glyph_draw.c`, `glyph_draw.h` | Drawing those icons: shapes by signed distance and text with stb_truetype (from SavageWindRecomp, MIT), composed in the game's style (white body, grey symbol, translucent border) |
| `pad_icons.cpp`, `pad_icons.h` | The same icons with ImGui primitives for the "Controller" column of Controls (F1 menu and start screen) |

`native_prompts.c`: experimental Orbitals Unreal native prompt hooks (1.0.5 checked by recomp/native_prompts.py).
The legacy PicFont path is distinct. `ORBITALS_NATIVE_PROMPTS=1` opts in. Each prompt follows the gamepad of the player
it is for (the owning local player's ControllerId, `input_player_pad_family`); without one, player 1's icons.

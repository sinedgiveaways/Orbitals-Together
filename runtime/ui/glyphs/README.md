# runtime/ui/glyphs

Button icons matching the controller: in the game's icon sheet and in the menu.

| File | What it is |
|---|---|
| `glyphs.c`, `glyphs.h` | Button icons matching the controller: the game's icon sheet (PicFont, 40 cells) is redrawn on upload with Xbox, PlayStation or keyboard and mouse buttons, following the bindings; `ORBITALS_BUTTON_ICONS` (auto from the last device). `ORBITALS_GLYPH_DUMP=<dir>` dumps the sheet |
| `glyph_draw.c`, `glyph_draw.h` | Drawing those icons: shapes by signed distance and text with stb_truetype (from SavageWindRecomp, MIT), composed in the game's style (white body, grey symbol, translucent border) |
| `pad_icons.cpp`, `pad_icons.h` | The same icons with ImGui primitives for the "Controller" column of Controls (F1 menu and start screen) |
| `native_prompts.c` | The game's own button prompts (its Unreal icon maps, 1.0.5 entries checked by `recomp/native_prompts.py`) with the icons of the controller of the player each prompt is for (the owning local player's ControllerId, `input_player_pad_family`; menu panels by name; without one, player 1's). Distinct from the PicFont path above. `ORBITALS_NATIVE_PROMPTS` |
| `lobby_art.c` | The local game's controller screen: its Pro Controller and Joy-Con drawings (BGRA8 1024 x 512 textures, known by a hash of their level 0) drawn again at upload with a photo of each player's DualSense or Xbox controller; others keep the game's drawing. Off with `ORBITALS_NATIVE_PROMPTS=0` |
| `pad-dualsense.png`, `pad-xbox.png`, `controller-photos.txt` | The photos `lobby_art.c` builds in, with the source and licence of each (shipped in the release's `licenses/`) |

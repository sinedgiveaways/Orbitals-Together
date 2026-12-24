// Button icons for the device in use (ui/glyphs/glyphs.c): MKW's button glyph sheet (PicFont), redrawn as it is uploaded.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The texture's level 0, as uploaded: format (NVN), w x h texels, its linear rows `row` bytes apart in lin. When it is the
// button glyph sheet its texels are replaced by the icons for the device in use; returns 1 when it is the sheet (whether
// or not it changed it), so the caller can upload it again when glyphs_generation changes.
int glyphs_apply(uint64_t addr, int format, uint32_t w, uint32_t h, uint8_t *lin, uint32_t row);

// The icons in effect: ORBITALS_BUTTON_ICONS, or with "auto" the device used last (input_last_device) and the controller's
// labels. Any thread.
enum { GLYPHS_NINTENDO, GLYPHS_XBOX, GLYPHS_PLAYSTATION, GLYPHS_KEYBOARD };
int glyphs_kind(void);

// Changes whenever the icons to draw change (device, controller, bindings, setting); polled by the upload path.
uint32_t glyphs_generation(void);

// The lobby's controller pictures (lobby_art.c): level 0 of a texture as uploaded, as glyphs_apply. When it is one of
// them it is drawn again with each player's controller; returns 1 then (changed or not), so the caller uploads it
// again when lobby_art_generation changes.
int lobby_art_apply(uint64_t addr, int format, uint32_t w, uint32_t h, uint8_t *lin, uint32_t row);
uint32_t lobby_art_generation(void);   // changes with the players' controllers and the setting

// The game's own prompts (native_prompts.c): checks the 1.0.5 character screen in the loaded image and hooks its
// selection change. Before hostfn_seal.
void native_prompts_boot(void);

#ifdef __cplusplus
}
#endif

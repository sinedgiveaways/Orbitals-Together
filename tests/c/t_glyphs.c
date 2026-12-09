// The icons in effect (glyphs_kind) for test_glyphs_kind.py: glyphs.c with real glyph_draw.c and stubs for the input
// layer and cfg (the environment as the settings, cfg_value's default "auto" when unset); no game, SDL or GPU is
// needed. argv: <south label> <east label> <layout in effect>, labels as A|B|X|Y|CROSS|NONE, layout as nintendo|xbox|none
// (-1, no gamepad); prints kind=<n> and generation=<u>.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "glyphs.h"
#include "input.h"
#include "input_map.h"

static int g_south = PAD_LABEL_NONE, g_east = PAD_LABEL_NONE, g_layout = -1;

void rt_log(const char *fmt, ...) { (void)fmt; }
const unsigned char *menu_look_font_data(void) { return NULL; }
const char *cfg_get(const char *name) { return getenv(name); }
const char *cfg_value(const char *name) { const char *e = cfg_get(name); return e && *e ? e : "auto"; }
int input_last_device(void) { return INPUT_DEVICE_PAD; }
int input_pad_layout(void) { return g_layout; }
int input_pad_label(int pad) { return pad == PAD_SOUTH ? g_south : pad == PAD_EAST ? g_east : PAD_LABEL_NONE; }
void input_map_snapshot(struct InputMap *m) { memset(m, 0, sizeof *m); }
uint32_t input_key_char(int key) { (void)key; return 0; }

static int label(const char *s) {
    if (!strcmp(s, "A")) return PAD_LABEL_A;
    if (!strcmp(s, "B")) return PAD_LABEL_B;
    if (!strcmp(s, "X")) return PAD_LABEL_X;
    if (!strcmp(s, "Y")) return PAD_LABEL_Y;
    if (!strcmp(s, "CROSS")) return PAD_LABEL_CROSS;
    return PAD_LABEL_NONE;
}

int main(int argc, char **argv) {
    if (argc != 4) return 2;
    g_south = label(argv[1]);
    g_east = label(argv[2]);
    g_layout = !strcmp(argv[3], "nintendo") ? PAD_LAYOUT_NINTENDO : !strcmp(argv[3], "xbox") ? PAD_LAYOUT_XBOX : -1;
    printf("kind=%d\ngeneration=%u\n", glyphs_kind(), glyphs_generation());
    return 0;
}

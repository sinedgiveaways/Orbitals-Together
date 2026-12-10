// Ultrawide (patch set ultrawide, ORBITALS_ULTRAWIDE): the four calls of FParse::Resolution (main+0x35d2360) come
// here. Unreal parses "WxH" strings there: the r.SetRes console command (main+0x34cadb0, main+0x34cae14), the game
// engine's resolution setting (main+0x2d75f34) and main+0x35d2f3c. The game's output is 1920x1080 and nothing in the
// runtime decides it; this is where the ultrawide toggle widens it: a parsed 1920x1080 gets the window's aspect when
// the window is wider than 16:9 (the height stays, the width becomes height * aspect, even), so the game renders a
// wider picture and the ultrawide-yfov set's Hor+ projection (patches-v1.txt, issue #38) fills it. ORBITALS_ASPECT
// ("21:9", "32:9", a number such as 2.37) overrides the window's aspect. The first 32 calls are logged with the
// string, the size, the window mode and the caller, so a log says which call gives the game's output.
//
// What this does not do: anchor the HUD (the game's 2D keeps its own rectangle; gfx_present.c's movie pillarbox
// covers the movies). On a 16:9 window (or fullscreen on a 16:9 monitor) nothing widens and the toggle only changes
// the projection's FOV decision, which at 16:9 shows the same picture.
//
// From feat/ultrawide-experiment (26ed347), with ORBITALS_ASPECT kept as the override and the window's aspect taking
// ORBITALS_ULTRAWIDE's place.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfg.h"
#include "gfx.h"
#include "host.h"
#include "platform/platform.h"

#define FPARSE_RESOLUTION 0x70035d2360ull   // main+0x35d2360: bool FParse::Resolution(const TCHAR *In, uint32 &X, uint32 &Y, int32 &Mode)
#define LOG_CALLS 32

// The aspect to widen a parsed 1920x1080 to, 0 to keep it: ORBITALS_ASPECT ("21:9", "32:9", 2.37) when set, else the
// window's aspect (gfx_window_shape, the same shape the window shows) when the ultrawide toggle is on and it is wider
// than 16:9.
static double wanted_aspect(void) {
    const char *s = cfg_get("ORBITALS_ASPECT");   // 21:9, 32:9 or a number: a parsed 1920x1080 gets that aspect
    if (s && *s) {
        char *end;
        double a = strtod(s, &end);
        if (end != s && *end == ':') {
            double b = strtod(end + 1, NULL);
            a = b > 0 ? a / b : 0;
        }
        return a > 16.0 / 9.0 + 0.01 && a < 8 ? a : 0;
    }
    if (!cfg_bool("ORBITALS_ULTRAWIDE")) return 0;
    int w = 0, h = 0;
    if (!gfx_window_shape(&w, &h) || w <= 0 || h <= 0) return 0;
    double a = (double)w / (double)h;
    return a > 16.0 / 9.0 + 0.01 && a < 8 ? a : 0;
}

void ultrawide_resolution(Cpu *c) {
    static uint32_t calls;
    uint64_t str = c->x[0], px = c->x[1], py = c->x[2], pm = c->x[3], lr = c->x[30];
    uint64_t ret = rt_call(c, FPARSE_RESOLUTION, 4, str, px, py, pm);   // the game's own parser, arguments untouched
    uint32_t n = __atomic_add_fetch(&calls, 1, __ATOMIC_RELAXED);
    if (!(ret & 1) || !px || !py) {
        if (n <= LOG_CALLS) rt_log("ultrawide: FParse::Resolution from main+%#llx: not a size", (unsigned long long)(lr - 4 - 0x7000000000ull));
        return;
    }
    uint32_t x = LD32(px), y = LD32(py);
    int32_t mode = pm ? (int32_t)LD32(pm) : -1;
    double a = wanted_aspect();
    uint32_t nx = x;
    if (a > 0 && x == 1920 && y == 1080) {
        nx = (uint32_t)(y * a + 0.5) & ~1u;
        ST32(px, nx);
    }
    if (n <= LOG_CALLS) {
        char text[40] = "";
        uint16_t w[24] = {0};
        if (str && plat_mem_read(str, w, sizeof w - 2)) {
            size_t k = 0;
            for (; k < 23 && w[k]; k++) text[k] = w[k] < 127 && w[k] >= 32 ? (char)w[k] : '?';
            text[k] = 0;
        }
        rt_log("ultrawide: FParse::Resolution(\"%s\") from main+%#llx: %ux%u mode %d", text,
               (unsigned long long)(lr - 4 - 0x7000000000ull), x, y, mode);
        if (nx != x) rt_log("ultrawide:   aspect %.3f: width %u -> %u", a, x, nx);
    }
}

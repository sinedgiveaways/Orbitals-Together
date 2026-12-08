// Ultrawide experiment (patch set ultrawide, ORBITALS_ASPECT): the four calls of FParse::Resolution (main+0x35d2360) come
// here. Unreal parses "WxH" strings there: the r.SetRes console command (main+0x34cadb0, main+0x34cae14), the game
// engine's resolution setting (main+0x2d75f34) and main+0x35d2f3c. The game's output is 1920x1080 and nothing in the
// runtime decides it; this is where the experiment widens it when ORBITALS_ASPECT is set (21:9, 32:9 or a number such as
// 2.37) and the parsed size is 1920x1080: the height stays, the width becomes height * aspect, even. The first 32 calls
// are logged with the string, the size, the window mode and the caller, set or not, so a log says which call gives the
// game's output. Nothing else changes: a run without ORBITALS_ASPECT only logs.
//
// What this does not do: widen the field of view (Unreal's cameras decide whether they take more on the sides or
// keep bars: the experiment shows it), anchor the HUD, or pillarbox the movies (gfx_present.c g_aspect, left from the
// first game, has no caller).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfg.h"
#include "host.h"
#include "platform/platform.h"

#define FPARSE_RESOLUTION 0x70035d2360ull   // main+0x35d2360: bool FParse::Resolution(const TCHAR *In, uint32 &X, uint32 &Y, int32 &Mode)
#define LOG_CALLS 32

// ORBITALS_ASPECT as a number, 0 when unset, malformed or not wider than 16:9 ("21:9", "32:9", "2.37").
static double wanted_aspect(void) {
    const char *s = cfg_get("ORBITALS_ASPECT");   // 21:9, 32:9 or a number: a parsed 1920x1080 gets that aspect (experiment)
    if (!s || !*s) return 0;
    char *end;
    double a = strtod(s, &end);
    if (end != s && *end == ':') {
        double b = strtod(end + 1, NULL);
        a = b > 0 ? a / b : 0;
    }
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
        if (nx != x) rt_log("ultrawide:   ORBITALS_ASPECT %s: width %u -> %u", cfg_get("ORBITALS_ASPECT"), x, nx);
    }
}

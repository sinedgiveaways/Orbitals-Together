// 3D resolution (patch set render-scale, ORBITALS_RENDER_SCALE in the Graphics tab, "stock" by default): the
// percentage of the picture Unreal renders the 3D at, the HUD staying at full size. FSR (ORBITALS_UPSCALER) only
// scales the finished picture.
//
// Why a patch: the game's own upscaler setting (UKeplerGameSetting_Upscaler, "TSR" with TSR_Low/Medium/High/Epic;
// main+0x410e5a0, vtable main+0x8749d70 slot 6) sets sg.AntiAliasingQuality to the level, then
//     r.ScreenPercentage->Set(Printf("%g", (double)table[level]), r.ScreenPercentage->GetFlags() & SetByMask)
// with table the float array at this+8 (count at this+0x10). Set with the CVar's own priority always passes, so the
// game rewrites what an Engine.ini [SystemSettings] or -DPCVars put there: both were tried on 22/12/2026 (PR #172) and
// a Shift+F9 dump at 50 % still had 960x1080 per split-screen view. Found in exefs build d6efcc0a51c1c792 through the
// ADRP+ADD reference to the UTF-16 name at main+0x73a97c4 (docs/ai-memory.md).
//
// The Printf call at main+0x410e6c8 comes here (recomp/patches-v1.txt): d0 holds the game's percentage. We log the
// table and the value the game picked (the level itself is no longer in a register there: it is found in the table),
// put the chosen percentage in d0 when the setting is not stock, and call the game's Printf with every other register
// untouched, so the Set that follows writes our value with the game's own priority.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfg.h"
#include "host.h"

#define PRINTF_FN 0x7000066280ull   // main+0x66280: FString::Printf, result in *x8, format x0, value d0
#define LOG_CALLS 16

static double d_of(__uint128_t v) {
    uint64_t lo = (uint64_t)v;
    double d;
    memcpy(&d, &lo, sizeof d);
    return d;
}

static __uint128_t v_of(double d) {
    uint64_t lo;
    memcpy(&lo, &d, sizeof lo);
    return (__uint128_t)lo;   // a scalar write to d0 clears the upper half
}

// The percentage the player chose: 0 for stock (the game's own).
static int wanted(void) {
    const char *v = cfg_value("ORBITALS_RENDER_SCALE");
    if (!v || !strcmp(v, "stock")) return 0;
    int p = atoi(v);
    return p >= 25 && p <= 100 ? p : 0;
}

void render_scale_percent(Cpu *c) {
    static uint32_t calls;
    uint32_t n = __atomic_add_fetch(&calls, 1, __ATOMIC_RELAXED);
    double game = d_of(c->v[0]);
    int pct = wanted();
    if (n <= LOG_CALLS) {
        // this (x20) is the setting: its table of percentages per level, to name the level the game applied
        uint64_t self = c->x[20], table = self ? LD64(self + 8) : 0;
        int32_t count = self ? (int32_t)LD32(self + 0x10) : 0;
        char list[128] = "";
        int level = -1;
        size_t k = 0;
        for (int32_t i = 0; table && i < count && i < 8; i++) {
            uint32_t bits = LD32(table + 4 * (uint64_t)i);
            float f;
            memcpy(&f, &bits, sizeof f);
            if ((double)f == game && level < 0) level = i;
            k += (size_t)snprintf(list + k, sizeof list - k, "%s%g", i ? " " : "", (double)f);
            if (k >= sizeof list) k = sizeof list - 1;
        }
        rt_log("render scale: the game's upscaler setting writes r.ScreenPercentage=%g (level %d of [%s]); %s", game,
               level, list, pct ? "replaced" : "stock, kept");
        if (pct) rt_log("render scale:   r.ScreenPercentage=%d (ORBITALS_RENDER_SCALE)", pct);
    }
    if (pct) c->v[0] = v_of((double)pct);
    rt_call(c, PRINTF_FN, 2, c->x[0], c->x[1]);   // x8 (the result) and d0 pass through as they are
}

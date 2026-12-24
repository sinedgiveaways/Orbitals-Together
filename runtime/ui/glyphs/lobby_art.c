// The controller pictures of the local game's lobby ("Partie locale", the two controllers on red), to show each player's
// own controller there. Codex's handoff (24/12/2026, from the PS5 port's recipe) names four textures,
// T_UI_LobbyScreen_ControllerNS2Pro_L/R_Flipbook and T_UI_LobbyScreen_ControllerNS2_L/R_Flipbook, 1024 x 512, two frames
// side by side, BGRA8 on the PS5. Which uploads they are on the Switch 2 build is not known yet: for now every
// 1024 x 512 or 512 x 1024 texture uploaded is logged once with its format and a hash of its level 0, and with
// ORBITALS_DIAGNOSTIC the plain RGBA8/BGRA8 ones are saved as PNG beside the run's captures (at most 24), so the four can
// be told apart in the player's diagnostic. Nothing is changed.
#include "glyphs.h"
#include "cfg.h"
#include "host.h"
#include "vk.h"
#include "core/diag/capture.h"
#include "platform/platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FMT_RGBA8 0x25
#define FMT_RGBA8_SRGB 0x38
#define FMT_BGRA8 0x9a
#define FMT_BGRA8_SRGB 0x9c

static uint64_t fnv1a(const uint8_t *p, size_t n, uint64_t h) {
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

void lobby_art_seen(uint64_t addr, int format, uint32_t w, uint32_t h, const uint8_t *lin, uint32_t row) {
    if (!lin || !((w == 1024 && h == 512) || (w == 512 && h == 1024))) return;
    int plain = format == FMT_RGBA8 || format == FMT_RGBA8_SRGB || format == FMT_BGRA8 || format == FMT_BGRA8_SRGB;
    uint64_t hash = 0xcbf29ce484222325ull;
    if (plain && row >= w * 4)
        for (uint32_t y = 0; y < h; y++) hash = fnv1a(lin + (size_t)y * row, (size_t)w * 4, hash);
    static struct { uint64_t addr, hash; } seen[64];
    static PlatMutex lock = PLAT_MUTEX_INIT;
    static int nseen, dumped;
    plat_mutex_lock(&lock);
    for (int i = 0; i < nseen; i++)
        if (seen[i].addr == addr && seen[i].hash == hash) { plat_mutex_unlock(&lock); return; }
    if (nseen == 64) { plat_mutex_unlock(&lock); return; }
    seen[nseen].addr = addr, seen[nseen].hash = hash, nseen++;
    int dump = plain && row >= w * 4 && dumped < 24 && diag_on();
    if (dump) dumped++;
    plat_mutex_unlock(&lock);
    char path[512] = "";
    if (dump) {
        const char *dir = diag_session_path();
        uint8_t *rgba = dir && *dir ? malloc((size_t)w * h * 4) : NULL;
        if (rgba) {
            int bgra = format == FMT_BGRA8 || format == FMT_BGRA8_SRGB;
            for (uint32_t y = 0; y < h; y++) {
                const uint8_t *s = lin + (size_t)y * row;
                uint8_t *d = rgba + (size_t)y * w * 4;
                for (uint32_t x = 0; x < w; x++, s += 4, d += 4)
                    d[0] = s[bgra ? 2 : 0], d[1] = s[1], d[2] = s[bgra ? 0 : 2], d[3] = s[3];
            }
            snprintf(path, sizeof path, "%s/lobby-art-%llx-%016llx.png", dir, (unsigned long long)addr,
                     (unsigned long long)hash);
            rt_write_png(path, rgba, w, h);
            free(rgba);
        }
    }
    rt_log("lobby art: %ux%u texture %#llx format %#x, level 0 hash %016llx%s%s", w, h, (unsigned long long)addr, format,
           (unsigned long long)hash, *path ? ", saved as " : "", path);
}

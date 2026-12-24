// The controller pictures of the local game's lobby ("Partie locale", the two controllers on red) show each player's
// own controller: a photo of a DualSense or an Xbox controller (pad-dualsense.png, pad-xbox.png; sources and licences in
// controller-photos.txt) instead of the game's Switch drawings, for a player whose gamepad is a PlayStation or an Xbox
// one (input_player_pad_family). A Nintendo gamepad, a keyboard or no gamepad keep the game's drawing.
//
// The textures (Sined's diagnostic of 24/12/2026, build 11): BGRA8 sRGB 1024 x 512, two 512 x 512 frames side by side,
// the controller facing and turned (the turned one when the player is ready). Told apart by a hash of their level 0 as
// the game uploads it: the Pro Controller on the left (player 1), on the right (player 2, uploaded when it joins with a
// gamepad) and the Joy-Con grip on the right (player 2 before it joins). The left Joy-Con grip was not seen on a PC.
// The halo behind a ready controller comes from another texture (a 512 x 1024 sheet of silhouettes) and keeps the Pro
// Controller's outline.
//
// Each frame keeps its place and size: the photo is fitted into the bounding box of the drawing's opaque texels, and
// turned in the second frame as the Pro Controller turns between its two frames on that side (measured on the
// drawings by their alpha's second moments: +7.8 degrees on the left, -9.5 on the right; the Joy-Con grip's outline
// gave -40.6, so the right side's value serves it too).
// ORBITALS_NATIVE_PROMPTS=0 keeps the game's pictures, as it keeps its prompts.
#include "glyphs.h"
#include "cfg.h"
#include "host.h"
#include "input.h"
#include "platform/platform.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "stb_image.h"   // its implementation is compiled in ui/launcher/launcher_image.cpp (PNG and JPEG)

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
// Relative to this file: #embed does not search the -I directories (ui/launcher/launcher_image.cpp)
static const unsigned char photo_dualsense[] = {
#embed "pad-dualsense.png"
};
static const unsigned char photo_xbox[] = {
#embed "pad-xbox.png"
};
#pragma clang diagnostic pop

#define FMT_BGRA8 0x9a
#define FMT_BGRA8_SRGB 0x9c
#define W 1024
#define H 512
#define FRAME 512

static const struct { uint64_t hash; int player; float turn; const char *what; } k_art[] = {
    {0x1ef7edd3aaa10b95ull, 0, 7.8f, "Pro Controller, left"},
    {0x5e19b1f389aad482ull, 1, -9.5f, "Pro Controller, right"},
    {0x1e971881be1605f7ull, 1, -9.5f, "Joy-Con grip, right"},
};

static uint64_t fnv1a(const uint8_t *p, size_t n, uint64_t h) {
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

static int enabled(void) {
    const char *opt = cfg_get("ORBITALS_NATIVE_PROMPTS");
    return !opt || strcmp(opt, "0") != 0;
}

// The photo for a gamepad family, RGBA, decoded once; NULL for a family without one.
typedef struct { uint8_t *px; int w, h; } Photo;
static const Photo *photo(int family) {
    static Photo ph[2];
    static int tried[2];
    static PlatMutex lock = PLAT_MUTEX_INIT;
    int i = family == PAD_FAMILY_PLAYSTATION ? 0 : family == PAD_FAMILY_XBOX ? 1 : -1;
    if (i < 0) return NULL;
    plat_mutex_lock(&lock);
    if (!tried[i]) {
        tried[i] = 1;
        int ch = 0;
        ph[i].px = i ? stbi_load_from_memory(photo_xbox, (int)sizeof photo_xbox, &ph[i].w, &ph[i].h, &ch, 4)
                     : stbi_load_from_memory(photo_dualsense, (int)sizeof photo_dualsense, &ph[i].w, &ph[i].h, &ch, 4);
        if (!ph[i].px) rt_log("lobby art: the %s photo does not decode", i ? "Xbox" : "DualSense");
    }
    plat_mutex_unlock(&lock);
    return ph[i].px ? &ph[i] : NULL;
}

// The opaque texels of one frame of the game's drawing: their box.
typedef struct { float x0, y0, x1, y1; int ok; } Shape;
static Shape shape_of(const uint8_t *lin, uint32_t row, int frame) {
    Shape s = {1e9f, 1e9f, -1, -1, 0};
    int n = 0;
    for (int y = 0; y < H; y++) {
        const uint8_t *p = lin + (size_t)y * row + (size_t)frame * FRAME * 4;
        for (int x = 0; x < FRAME; x++, p += 4) {
            if (p[3] < 128) continue;
            if (x < s.x0) s.x0 = (float)x;
            if (x > s.x1) s.x1 = (float)x;
            if (y < s.y0) s.y0 = (float)y;
            if (y > s.y1) s.y1 = (float)y;
            n++;
        }
    }
    s.ok = n >= 1000;
    return s;
}

// Bilinear sample of the photo at (u, v) texels, straight alpha; 0 outside.
static void sample(const Photo *ph, float u, float v, float out[4]) {
    out[0] = out[1] = out[2] = out[3] = 0;
    if (u < -0.5f || v < -0.5f || u > ph->w - 0.5f || v > ph->h - 0.5f) return;
    int x0 = (int)floorf(u), y0 = (int)floorf(v);
    float fx = u - x0, fy = v - y0;
    for (int k = 0; k < 4; k++) {
        int x = x0 + (k & 1), y = y0 + (k >> 1);
        if (x < 0 || y < 0 || x >= ph->w || y >= ph->h) continue;
        float wgt = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy);
        const uint8_t *p = ph->px + ((size_t)y * ph->w + x) * 4;
        float a = p[3] * wgt;
        out[0] += p[0] * a, out[1] += p[1] * a, out[2] += p[2] * a, out[3] += a;
    }
    if (out[3] > 0) out[0] /= out[3], out[1] /= out[3], out[2] /= out[3];
}

// One frame drawn again: the photo turned by `turn`, as large as fits the drawing's box, at its centre.
static void draw_frame(uint8_t *lin, uint32_t row, int frame, const Shape *box, const Photo *ph, float turn) {
    float cs = cosf(turn), sn = sinf(turn), pw = (float)ph->w, phh = (float)ph->h;
    float ew = fabsf(pw * cs) + fabsf(phh * sn), eh = fabsf(pw * sn) + fabsf(phh * cs);   // the turned photo's extent
    float bw = box->x1 - box->x0 + 1, bh = box->y1 - box->y0 + 1, scale = fminf(bw / ew, bh / eh);
    float cx = (box->x0 + box->x1) / 2, cy = (box->y0 + box->y1) / 2;
    for (int y = 0; y < H; y++) {
        uint8_t *p = lin + (size_t)y * row + (size_t)frame * FRAME * 4;
        for (int x = 0; x < FRAME; x++, p += 4) {
            float dx = (x - cx) / scale, dy = (y - cy) / scale, c[4];
            sample(ph, dx * cs + dy * sn + pw / 2 - 0.5f, -dx * sn + dy * cs + phh / 2 - 0.5f, c);
            p[0] = (uint8_t)(c[2] + 0.5f), p[1] = (uint8_t)(c[1] + 0.5f), p[2] = (uint8_t)(c[0] + 0.5f);
            p[3] = (uint8_t)(c[3] > 255 ? 255 : c[3] + 0.5f);
        }
    }
}

int lobby_art_apply(uint64_t addr, int format, uint32_t w, uint32_t h, uint8_t *lin, uint32_t row) {
    if (!lin || w != W || h != H || row < W * 4 || (format != FMT_BGRA8 && format != FMT_BGRA8_SRGB)) return 0;
    uint64_t hash = 0xcbf29ce484222325ull;
    for (uint32_t y = 0; y < H; y++) hash = fnv1a(lin + (size_t)y * row, W * 4, hash);
    int k = -1;
    for (unsigned i = 0; i < sizeof k_art / sizeof k_art[0]; i++)
        if (k_art[i].hash == hash) k = (int)i;
    if (k < 0) return 0;
    int family = enabled() ? input_player_pad_family(k_art[k].player) : PAD_FAMILY_NONE;
    const Photo *ph = photo(family);
    if (ph) {
        Shape s0 = shape_of(lin, row, 0), s1 = shape_of(lin, row, 1);
        if (s0.ok && s1.ok) {
            draw_frame(lin, row, 0, &s0, ph, 0);
            draw_frame(lin, row, 1, &s1, ph, k_art[k].turn * 3.14159265f / 180);
        } else ph = NULL;
    }
    static unsigned logged;
    if (__atomic_fetch_add(&logged, 1, __ATOMIC_RELAXED) < 16)
        rt_log("lobby art: %s (%#llx) %s", k_art[k].what, (unsigned long long)addr,
               ph ? (family == PAD_FAMILY_PLAYSTATION ? "shows a DualSense" : "shows an Xbox controller")
                  : "keeps the game's drawing");
    return 1;
}

uint32_t lobby_art_generation(void) {
    if (!enabled()) return 0;
    return 1u | (uint32_t)input_player_pad_family(0) << 1 | (uint32_t)input_player_pad_family(1) << 4;
}

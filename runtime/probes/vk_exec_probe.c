// mkw --probe-vkexec: the Vulkan replay, through gfx_vulkan_backend. Sync part: empty
// submissions get consecutive fence values; fence_wait and fence_done agree; completion callbacks run in submit order on
// the completion thread; a guest-memory word a callback writes is visible once fence_wait returns; finish drains every
// submission; a present of a cleared vk_texture.c image (layout GENERAL) reads back exactly through the swapchain
// capture. Clear part: a hand-built op stream (SET_RT to an RGBA8 and a D32 texture, whole-target clears,
// then scissored clears) through submit reads back exactly with read_texels. Rtstats part: ORBITALS_RTSTATS's rules on
// cleared targets (test_rtstats). Target history part: which targets count as rendered recently (test_recent).
// Depth bounds part: SetDepthBounds' test on the depth stored in a D32 attachment (test_depth_bounds).
// Texel copy part: an unaligned uniform texel buffer read by a compute dispatch sees the GPU's writes (test_texel_gpu_copy).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfg.h"
#include "gfx.h"
#include "hdr_fullscreen_spv.h"
#include "host.h"
#include "nvn_api.h"
#include "nvn_tex.h"
#include "tex.h"
#include "vk.h"
#include "vk_exec.h"
#include "vk_exec_internal.h"
#include "platform/platform.h"
#include "probe_texel_read_spv.h"
#include "solid_spv.h"

#define SUBMITS 100
#define TAIL 10
#define TEX_W 256
#define TEX_H 144
#define CHECK(cond, ...)                                                                                                \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            printf("probe-vkexec: FAILED: ");                                                                          \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static uint32_t main_tid;
static uint64_t ran[SUBMITS + TAIL + 8];
static long nran, on_main;

static void note(void *arg) {   // completion thread
    if (nran < (long)(sizeof ran / sizeof ran[0])) ran[nran] = (uint64_t)(uintptr_t)arg;
    nran++;
    if (plat_thread_id() == main_tid) on_main++;
}

typedef struct { volatile uint32_t *word; uint32_t value; } WordWrite;
static void write_word(void *arg) {
    const WordWrite *w = arg;
    *w->word = w->value;
}

static long ran_now(void) { return __atomic_load_n(&nran, __ATOMIC_ACQUIRE); }

// Target history (vk_exec_rt.c): which draws wait for a pending pipeline as one-shot and which are skipped. A target
// rendered every frame and one whose layers take turns (one of 12 a frame) are recent; one rendered once long ago, or
// never, is not.
static int test_recent(void) {
    VkExecTarget every = {.image = (VkImage)(uintptr_t)0x1000}, turn = {.image = (VkImage)(uintptr_t)0x2000, .base_layer = 5};
    VkExecTarget once = {.image = (VkImage)(uintptr_t)0x3000}, never = {.image = (VkImage)(uintptr_t)0x4000};
    tfr_note(&every, 99), tfr_note(&every, 100);
    tfr_note(&turn, 88), tfr_note(&turn, 100);
    tfr_note(&once, 40), tfr_note(&once, 100);
    CHECK(tfr_recent(&every, 100), "a target rendered in the previous frame is not recent");
    CHECK(tfr_recent(&turn, 100), "a layer rendered 12 frames before (one layer of 12 a frame) is not recent");
    CHECK(tfr_recent(&turn, 112), "a layer rendered 12 frames before, not yet in this frame, is not recent");
    CHECK(!tfr_recent(&once, 100), "a target last rendered 60 frames before is recent");
    CHECK(!tfr_recent(&once, 200), "a target last rendered 100 frames before is recent");
    CHECK(!tfr_recent(&never, 100), "a target never rendered is recent");
    return 0;
}

static int test_sync(const GfxBackend *b, uint8_t *guest, uint64_t *first, uint64_t *last) {
    // An empty recording as the front end hands it over: {OP_BEGIN, OP_END}.
    static op_hdr empty[2] = {{OP_BEGIN, sizeof(op_hdr)}, {OP_END, sizeof(op_hdr)}};
    uint64_t handles[2] = {(uint64_t)(uintptr_t)empty, (uint64_t)(uintptr_t)empty};
    uint64_t prev = b->fence_done();
    *first = prev + 1;
    for (int i = 0; i < SUBMITS; i++) {
        vk_completion_add(prev + 1, note, (void *)(uintptr_t)(prev + 1));   // queued before the value exists, as vk_exec.c does
        uint64_t f = b->submit(i % 3 ? handles : NULL, i % 3);
        CHECK(f == prev + 1, "submission %d got fence %llu after %llu", i, (unsigned long long)f, (unsigned long long)prev);
        CHECK(b->fence_done() <= f, "fence_done %llu ahead of the newest submission %llu",
              (unsigned long long)b->fence_done(), (unsigned long long)f);
        CHECK(!b->fence_wait(f + 1, 0), "fence_wait of a value never submitted returned 1");
        if (i % 10 == 9) {
            CHECK(b->fence_wait(f, 5000000000ull), "fence_wait(%llu) timed out", (unsigned long long)f);
            CHECK(b->fence_done() >= f, "fence_done %llu after fence_wait(%llu)", (unsigned long long)b->fence_done(),
                  (unsigned long long)f);
            CHECK(ran_now() == i + 1, "%ld callbacks ran after fence_wait of submission %d", ran_now(), i);
        }
        prev = f;
    }
    // A guest-memory word written by a completion callback is visible to the waiter.
    volatile uint32_t *word = (volatile uint32_t *)(guest + 0x1000);
    *word = 0;
    static WordWrite ww;
    ww = (WordWrite){word, 0x5EC0DE01u};
    vk_completion_add(prev + 1, write_word, &ww);
    uint64_t f = b->submit(NULL, 0);
    CHECK(f == prev + 1, "word submission got fence %llu", (unsigned long long)f);
    CHECK(b->fence_wait(f, 5000000000ull), "fence_wait of the word submission timed out");
    CHECK(*word == 0x5EC0DE01u, "guest word is %#x after fence_wait", *word);
    prev = f;
    // finish drains everything.
    for (int i = 0; i < TAIL; i++) {
        vk_completion_add(prev + 1, note, (void *)(uintptr_t)(prev + 1));
        prev = b->submit(handles, 2);
    }
    b->finish();
    CHECK(b->fence_done() == prev, "fence_done %llu after finish, newest %llu", (unsigned long long)b->fence_done(),
          (unsigned long long)prev);
    CHECK(ran_now() == SUBMITS + TAIL, "%ld of %d callbacks ran after finish", ran_now(), SUBMITS + TAIL);
    for (int i = 0; i < SUBMITS + TAIL; i++) {
        uint64_t want = *first + (uint64_t)i + (i >= SUBMITS);   // the word submission sits between the two runs
        CHECK(ran[i] == want, "callback %d ran for fence %llu, expected %llu", i, (unsigned long long)ran[i],
              (unsigned long long)want);
    }
    CHECK(!on_main, "%ld callbacks ran on the submitting thread", on_main);
    *last = prev;
    return 0;
}

static uint8_t to_byte(float f) { return (uint8_t)(f * 255.0f + 0.5f); }

static int test_present(const GfxBackend *b, uint8_t *guest, int *w_out, int *h_out) {
    pool_t pool = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0x100000, .size = 0x100000,
                   .game_mem = guest + 0x100000};
    CHECK(b->pool_init(&pool), "pool_init of a CPU-visible pool");
    tex_t t;
    memset(&t, 0, sizeof t);
    t.magic = NVN_TEX_MAGIC;
    t.d.target = NVN_TEXTURE_TARGET_2D, t.d.format = NVN_FORMAT_RGBA8, t.d.width = TEX_W, t.d.height = TEX_H;
    t.d.depth = 1, t.d.levels = 1;
    nvn_tex_layout(&t.d, &t.L);
    CHECK(t.L.size <= pool.size, "texture storage %#llx exceeds the pool", (unsigned long long)t.L.size);
    t.pool = &pool, t.off = 0, t.mem = pool.mem, t.serial = 1;
    const VkTexImage *img = vk_texture_get(&t);
    CHECK(img && img->format == VK_FORMAT_R8G8B8A8_UNORM, "vk_texture_get of an RGBA8 texture");
    vk_texture_gpu_written(&t);   // the clear below is its content, not the storage
    const float rgba[4] = {0.2f, 0.4f, 0.6f, 1.0f};
    VkClearColorValue cv;
    memcpy(cv.float32, rgba, sizeof cv.float32);
    VkImageSubresourceRange rng = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkCommandBuffer cb = vk_upload_begin();
    vkCmdClearColorImage(cb, img->image, VK_IMAGE_LAYOUT_GENERAL, &cv, 1, &rng);
    vk_upload_end();

    uint64_t frames = gfx_stats().frames;
    // the exact colour check needs the bilinear blit: FSR's approximate reciprocals move a flat colour by 1/255
    plat_setenv("ORBITALS_UPSCALER", "bilinear");
    vk_present_capture(1);
    const int crop[4] = {0, 0, TEX_W, TEX_H};
    b->present(&t, crop, 0);
    b->finish();   // the queued present is submitted and, with capture on, read back
    const uint8_t *px;
    int w, h;
    VkFormat fmt;
    CHECK(vk_present_captured(&px, &w, &h, &fmt), "the present was not captured");
    CHECK(gfx_stats().frames == frames + 1, "frame counter %llu after one present from %llu",
          (unsigned long long)gfx_stats().frames, (unsigned long long)frames);
    uint8_t want[4] = {0, 0, 0, 255};
    if (fmt == VK_FORMAT_B8G8R8A8_UNORM) want[0] = to_byte(rgba[2]), want[1] = to_byte(rgba[1]), want[2] = to_byte(rgba[0]);
    else if (fmt == VK_FORMAT_R8G8B8A8_UNORM) want[0] = to_byte(rgba[0]), want[1] = to_byte(rgba[1]), want[2] = to_byte(rgba[2]);
    else CHECK(0, "swapchain format %d is not UNORM RGBA/BGRA", (int)fmt);
    uint32_t wv;
    memcpy(&wv, want, 4);
    const uint32_t *p = (const uint32_t *)px;
    for (long k = 0, n = (long)w * h; k < n; k++)
        CHECK(p[k] == wv, "presented pixel %ld is %08x, expected %08x", k, p[k], wv);
    vk_present_capture(0);
    b->texture_release(&t);
    b->pool_fini(&pool);
    *w_out = w, *h_out = h;
    return 0;
}

// ---- clear part: a hand-built op stream through submit, read back with read_texels.

static uint8_t *put(uint8_t *p, uint32_t op, const void *payload, uint32_t n) {
    op_hdr h = {op, (uint32_t)((sizeof h + n + 7) & ~7u)};
    memset(p, 0, h.size);
    memcpy(p, &h, sizeof h);
    if (n) memcpy(p + sizeof h, payload, n);
    return p + h.size;
}

static void init_tex(tex_t *t, pool_t *pool, int64_t off, int format) {
    memset(t, 0, sizeof *t);
    t->magic = NVN_TEX_MAGIC;
    t->d.target = NVN_TEXTURE_TARGET_2D, t->d.format = format, t->d.width = TEX_W, t->d.height = TEX_H;
    t->d.depth = 1, t->d.levels = 1;
    nvn_tex_layout(&t->d, &t->L);
    t->pool = pool, t->off = off, t->mem = pool->mem + off, t->serial = 100 + (uint64_t)off;
}

// Pixel of the RGBA8 target after the stream: the scissored second clear inside the rectangle, the first elsewhere.
#define SC_X 40
#define SC_Y 24
#define SC_W 64
#define SC_H 32

static int test_clear(const GfxBackend *b, uint8_t *guest, int *n_inside) {
    pool_t pool = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0x400000, .size = 0x200000,
                   .game_mem = guest + 0x400000};
    CHECK(b->pool_init(&pool), "pool_init of a CPU-visible pool for the clear part");
    static tex_t color, depth;   // payload texture pointers live as long as the submission
    init_tex(&color, &pool, 0, NVN_FORMAT_RGBA8);
    init_tex(&depth, &pool, 0x100000, NVN_FORMAT_DEPTH32F);
    CHECK(color.L.size <= 0x100000 && depth.L.size <= 0x100000, "clear-part textures exceed their pool halves");

    static _Alignas(8) uint8_t stream[4096];
    uint8_t *p = stream;
    p = put(p, OP_BEGIN, NULL, 0);
    p_set_rt rt;
    memset(&rt, 0, sizeof rt);
    rt.n = 1, rt.color[0] = &color, rt.depth = &depth;
    p = put(p, OP_SET_RT, &rt, sizeof rt);
    const p_clear_color c0 = {0, 0xf, {0.2f, 0.4f, 0.6f, 1.0f}};
    p = put(p, OP_CLEAR_COLOR, &c0, sizeof c0);   // whole target outside a pass: vkCmdClearColorImage
    const p_clear_ds d0 = {0.5f, 1, 0, 0xff};
    p = put(p, OP_CLEAR_DS, &d0, sizeof d0);      // vkCmdClearDepthStencilImage
    const p_scissor sc = {SC_X, SC_Y, SC_W, SC_H};
    p = put(p, OP_SCISSOR, &sc, sizeof sc);
    const p_clear_color c1 = {0, 0xf, {1.0f, 0.0f, 0.0f, 1.0f}};
    p = put(p, OP_CLEAR_COLOR, &c1, sizeof c1);   // scissored: a pass and vkCmdClearAttachments
    const p_clear_ds d1 = {0.25f, 1, 0, 0xff};
    p = put(p, OP_CLEAR_DS, &d1, sizeof d1);
    const p_scissor full = {0, 0, 1 << 20, 1 << 20};
    p = put(p, OP_SCISSOR, &full, sizeof full);   // leaves the replay's scissor unbounded for later submissions
    p = put(p, OP_END, NULL, 0);
    CHECK(p <= stream + sizeof stream, "op stream overflow");

    uint64_t handle = (uint64_t)(uintptr_t)stream;
    uint64_t f = b->submit(&handle, 1);
    CHECK(b->fence_wait(f, 5000000000ull), "fence_wait of the clear submission timed out");

    static uint32_t px[TEX_W * TEX_H];
    static float dpx[TEX_W * TEX_H];
    NVNcopyRegion r = {0, 0, 0, TEX_W, TEX_H, 1};
    b->read_texels(&color, NULL, &r, (uint8_t *)px, TEX_W * 4, TEX_W * TEX_H * 4);
    b->read_texels(&depth, NULL, &r, (uint8_t *)dpx, TEX_W * 4, TEX_W * TEX_H * 4);
    const uint8_t out_b[4] = {to_byte(0.2f), to_byte(0.4f), to_byte(0.6f), 255}, in_b[4] = {255, 0, 0, 255};
    uint32_t out_v, in_v;
    memcpy(&out_v, out_b, 4), memcpy(&in_v, in_b, 4);
    int inside = 0;
    for (int y = 0; y < TEX_H; y++)
        for (int x = 0; x < TEX_W; x++) {
            int in = x >= SC_X && x < SC_X + SC_W && y >= SC_Y && y < SC_Y + SC_H;
            inside += in;
            uint32_t want = in ? in_v : out_v;
            float dwant = in ? 0.25f : 0.5f;
            CHECK(px[y * TEX_W + x] == want, "colour texel (%d,%d) is %08x, expected %08x", x, y, px[y * TEX_W + x], want);
            CHECK(dpx[y * TEX_W + x] == dwant, "depth texel (%d,%d) is %g, expected %g", x, y, dpx[y * TEX_W + x], dwant);
        }
    b->texture_release(&color);
    b->texture_release(&depth);
    b->pool_fini(&pool);
    *n_inside = inside;
    return 0;
}

void vk_exec_draw_shutdown(void);   // vk_exec_view.c: the stand-in resources; the device must be idle
void vk_exec_xfer_shutdown(void);   // vk_exec_xfer.c: the occlusion query pool; the device must be idle

// ---- xfer part: copies, texture clear, event and counter through submit.

#define XF_W 64
#define XF_H 64
#define XF_BYTES (XF_W * XF_H * 4)

// Texture in the xfer pool at `off`.
static int xf_tex(tex_t *t, pool_t *pool, int64_t off, uint64_t serial) {
    init_tex(t, pool, off, NVN_FORMAT_RGBA8);
    t->d.width = XF_W, t->d.height = XF_H;
    nvn_tex_layout(&t->d, &t->L);
    t->serial = serial;
    return t->L.size <= 0x20000;
}

static int xf_submit(const GfxBackend *b, uint8_t *stream, uint8_t *end) {
    end = put(end, OP_END, NULL, 0);
    (void)stream;
    uint64_t handle = (uint64_t)(uintptr_t)stream;
    uint64_t f = b->submit(&handle, 1);
    return b->fence_wait(f, 5000000000ull);
}

static int test_xfer(const GfxBackend *b, uint8_t *guest, int *bytes) {
    pool_t pool = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0x800000, .size = 0x100000,
                   .game_mem = guest + 0x800000};
    CHECK(b->pool_init(&pool), "pool_init of a CPU-visible pool for the xfer part");
    uint8_t *m = pool.mem;
    static tex_t ta, tb, tc;
    CHECK(xf_tex(&ta, &pool, 0x40000, 201) && xf_tex(&tb, &pool, 0x60000, 202) && xf_tex(&tc, &pool, 0x80000, 203),
          "xfer textures exceed their pool slots");
    // Linear buffers: B2B source 0x0, target 0x1000 (4 KiB); texture source 0x2000, read-backs 0x6000 and 0xA000.
    for (int i = 0; i < 4096; i++) m[i] = (uint8_t)(i * 7 + 3), m[0x1000 + i] = 0;
    uint32_t *img = (uint32_t *)(m + 0x2000);
    for (int i = 0; i < XF_W * XF_H; i++) img[i] = 0x01010101u * (uint32_t)(i & 0xff) + (uint32_t)i * 0x00010000u;
    memset(m + 0x6000, 0, XF_BYTES), memset(m + 0xA000, 0, XF_BYTES);
    volatile uint32_t *event = (volatile uint32_t *)(m + 0xE000);
    NVNcounterData *ctr = (NVNcounterData *)(m + 0xE100), *sp = (NVNcounterData *)(m + 0xE200);
    *event = 0, ctr->counter = 99, ctr->timestamp = 0;
    sp->counter = 99, sp->timestamp = 0;

    static _Alignas(8) uint8_t stream[4096];
    uint8_t *p = stream;
    p = put(p, OP_BEGIN, NULL, 0);
    const p_copy_b2b bb = {(uint64_t)(uintptr_t)m, (uint64_t)(uintptr_t)(m + 0x1000), 4096};
    p = put(p, OP_COPY_B2B, &bb, sizeof bb);
    p_copy_b2t up;
    memset(&up, 0, sizeof up);
    up.src = (uint64_t)(uintptr_t)(m + 0x2000), up.tex = &ta, up.r = (NVNcopyRegion){0, 0, 0, XF_W, XF_H, 1};
    p = put(p, OP_COPY_B2T, &up, sizeof up);
    p_copy_b2t down = up;
    down.src = (uint64_t)(uintptr_t)(m + 0x6000);
    p = put(p, OP_COPY_T2B, &down, sizeof down);
    p_copy_t2t tt;
    memset(&tt, 0, sizeof tt);
    tt.src = &ta, tt.dst = &tb, tt.sr = tt.dr = up.r;
    p = put(p, OP_COPY_T2T, &tt, sizeof tt);
    down.tex = &tb, down.src = (uint64_t)(uintptr_t)(m + 0xA000);
    p = put(p, OP_COPY_T2B, &down, sizeof down);
    p_clear_tex ct;
    memset(&ct, 0, sizeof ct);
    ct.tex = &tc, ct.r = (NVNcopyRegion){0, 0, 0, XF_W, XF_H, 1}, ct.mask = 0xf;
    ct.c.f[0] = 0.2f, ct.c.f[1] = 0.4f, ct.c.f[2] = 0.6f, ct.c.f[3] = 1.0f;
    p = put(p, OP_CLEAR_TEX, &ct, sizeof ct);
    const p_signal_event ev1 = {event, NVN_EVENT_SIGNAL_MODE_WRITE, 7}, ev2 = {event, NVN_EVENT_SIGNAL_MODE_ADD, 5};
    p = put(p, OP_SIGNAL_EVENT, &ev1, sizeof ev1);
    p = put(p, OP_SIGNAL_EVENT, &ev2, sizeof ev2);
    const p_report_counter rc = {NVN_COUNTER_TYPE_TIMESTAMP, (uint64_t)(uintptr_t)ctr};
    p = put(p, OP_REPORT_COUNTER, &rc, sizeof rc);
    // Samples passed: a reset, no draw, a report: {0, time} through the occlusion-query path.
    const p_reset_counter rs = {NVN_COUNTER_TYPE_SAMPLES_PASSED};
    p = put(p, OP_RESET_COUNTER, &rs, sizeof rs);
    const p_report_counter rsp = {NVN_COUNTER_TYPE_SAMPLES_PASSED, (uint64_t)(uintptr_t)sp};
    p = put(p, OP_REPORT_COUNTER, &rsp, sizeof rsp);
    CHECK(p <= stream + sizeof stream - sizeof(op_hdr), "xfer op stream overflow");
    CHECK(xf_submit(b, stream, p), "fence_wait of the xfer submission timed out");

    for (int i = 0; i < 4096; i++) CHECK(m[0x1000 + i] == m[i], "B2B byte %d is %02x, expected %02x", i, m[0x1000 + i], m[i]);
    for (int i = 0; i < XF_W * XF_H; i++) {
        CHECK(((uint32_t *)(m + 0x6000))[i] == img[i], "B2T then T2B texel %d is %08x, expected %08x", i,
              ((uint32_t *)(m + 0x6000))[i], img[i]);
        CHECK(((uint32_t *)(m + 0xA000))[i] == img[i], "T2T then T2B texel %d is %08x, expected %08x", i,
              ((uint32_t *)(m + 0xA000))[i], img[i]);
    }
    static uint32_t px[XF_W * XF_H];
    const NVNcopyRegion r = {0, 0, 0, XF_W, XF_H, 1};
    b->read_texels(&ta, NULL, &r, (uint8_t *)px, XF_W * 4, XF_BYTES);
    for (int i = 0; i < XF_W * XF_H; i++) CHECK(px[i] == img[i], "read_texels of the copied texture, texel %d is %08x", i, px[i]);
    b->read_texels(&tc, NULL, &r, (uint8_t *)px, XF_W * 4, XF_BYTES);
    const uint8_t cl[4] = {to_byte(0.2f), to_byte(0.4f), to_byte(0.6f), 255};
    uint32_t clv;
    memcpy(&clv, cl, 4);
    for (int i = 0; i < XF_W * XF_H; i++) CHECK(px[i] == clv, "CLEAR_TEX texel %d is %08x, expected %08x", i, px[i], clv);
    CHECK(*event == 12, "event word is %u after WRITE 7 and ADD 5", *event);
    // (ORBITALS_REPORT_AT_SUBMIT, the default: the front end writes timestamp reports at the submit, which this stream skips)
    if (nvn_report_at_submit())
        CHECK(ctr->counter == 99 && ctr->timestamp == 0, "a timestamp report the replay left alone is {%llu, %llu}",
              (unsigned long long)ctr->counter, (unsigned long long)ctr->timestamp);
    else
        CHECK(ctr->counter == 0 && ctr->timestamp != 0, "counter report is {%llu, %llu}", (unsigned long long)ctr->counter,
              (unsigned long long)ctr->timestamp);
    CHECK(sp->counter == 0 && sp->timestamp != 0, "samples-passed report after a reset and no draw is {%llu, %llu}",
          (unsigned long long)sp->counter, (unsigned long long)sp->timestamp);
    b->texture_release(&ta);
    b->texture_release(&tb);
    b->texture_release(&tc);
    b->pool_fini(&pool);
    *bytes = 4096 + 2 * XF_BYTES;
    return 0;
}

// c0 as vk_c0_fill builds it (CPU only): compute storage and uniform tables, dispatch size, unbound slots zero; the
// vertex stage's point size clamp and base instance.
static int test_c0(void) {
    static p_bind_buf ssbo[16], ubo[16];
    static uint8_t bank[VK_C0_BYTES];
    ssbo[1] = (p_bind_buf){5, 1, 0x12340000, 0x400};
    ubo[4] = (p_bind_buf){5, 4, 0x55660000, 0x100};
    const uint32_t dim[3] = {3, 2, 1};
    uint32_t u[4];
    uint64_t a;
    vk_c0_fill(bank, 5, ssbo, ubo, dim, 7, NULL, NULL, NULL);
    memcpy(u, bank + 0x4, 12);
    CHECK(u[0] == 3 && u[1] == 2 && u[2] == 1, "c0 dispatch size at 0x4 is %u %u %u", u[0], u[1], u[2]);
    memcpy(&a, bank + 0x320, 8), memcpy(u, bank + 0x328, 4);
    CHECK(a == 0x12340000 && u[0] == 0x400, "c0 0x320 (storage slot 1) is {%#llx, %#x}", (unsigned long long)a, u[0]);
    memcpy(&a, bank + 0x250, 8), memcpy(u, bank + 0x258, 4);
    CHECK(a == 0x55660000 && u[0] == 0x100, "c0 0x250 (uniform slot 4) is {%#llx, %#x}", (unsigned long long)a, u[0]);
    for (int i = 0; i < 16; i++) CHECK(!bank[0x310 + i], "c0 0x310 (unbound storage slot 0) byte %d is %02x", i, bank[0x310 + i]);
    CHECK(!bank[0x644] && !bank[0x610], "c0 of a compute stage has graphics words");
    // NVN2 compute: the program's packed table (2 uniform, 2 storage, 1 texture, 1 image entries from 0x10, no push
    // constant words: vk_c0_fill reads the fifth count too, and a 4-byte table let it read whatever byte came next)
    static uint64_t tex[128], img[32];
    static const uint8_t table[5] = {2, 2, 1, 1, 0};
    tex[0] = 0xab00012, img[0] = 0xcd00034, ubo[1] = (p_bind_buf){5, 1, 0x77880000, 0x40};
    vk_c0_fill(bank, 5, ssbo, ubo, dim, 7, table, tex, img);
    memcpy(&a, bank + 0x20, 8);
    CHECK(a == 0x77880000, "packed c0: uniform slot 1 at 0x20 is %#llx", (unsigned long long)a);
    memcpy(&a, bank + 0x40, 8), memcpy(u, bank + 0x48, 4);
    CHECK(a == 0x12340000 && u[0] == 0x400, "packed c0: storage slot 1 at 0x40 is {%#llx, %#x}", (unsigned long long)a, u[0]);
    memcpy(&a, bank + 0x50, 8);
    CHECK(a == 0xab00012, "packed c0: texture slot 0 at 0x50 is %#llx", (unsigned long long)a);
    memcpy(&a, bank + 0x58, 8);
    CHECK(a == 0xcd00034, "packed c0: image slot 0 at 0x58 is %#llx", (unsigned long long)a);
    CHECK(!bank[0x320], "packed c0 has NVN1's storage table");
    ubo[1] = (p_bind_buf){0};
    vk_c0_fill(bank, 0, ssbo, ubo, dim, 61, NULL, NULL, NULL);
    float ps;
    memcpy(&ps, bank + 0x610, 4), memcpy(u, bank + 0x644, 4);
    CHECK(ps == 2047.0f && u[0] == 61, "vertex c0: point size %g at 0x610, base instance %u at 0x644", ps, u[0]);
    memcpy(&a, bank + 0x120, 8);
    CHECK(a == 0x12340000 && !bank[0x200], "vertex c0: storage slot 1 at 0x120 is %#llx", (unsigned long long)a);
    return 0;
}

// ---- pitch part: a pitch texture the GPU writes holds the texels in its storage once the CPU has waited for the
// fence, as the pool memory does on the console. The shape is that of MKW's animation textures (RGBA16F 8x1218, 0x80
// bytes a row, 0x26100 bytes: over the small-target limit), which its CPU code reads in place.
#define PT_W 8
#define PT_H 1218

static int test_pitch(const GfxBackend *b, uint8_t *guest, int *bytes) {
    pool_t pool = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0x800000, .size = 0x100000,
                   .game_mem = guest + 0x800000};
    CHECK(b->pool_init(&pool), "pool_init of a CPU-visible pool for the pitch part");
    uint8_t *m = pool.mem;
    static tex_t t;   // the payload's texture pointer lives as long as the submission
    init_tex(&t, &pool, 0x40000, NVN_FORMAT_RGBA16F);
    t.d.width = PT_W, t.d.height = PT_H, t.d.flags = NVN_TEXTURE_FLAGS_LINEAR_RENDER_TARGET;
    nvn_tex_layout(&t.d, &t.L);
    t.serial = 301;
    uint32_t stride = nvn_tex_linear_stride(&t.d);
    CHECK(stride == 0x80 && t.L.size == (uint64_t)stride * PT_H && t.L.size > (64u << 10) && t.L.size <= 0x40000,
          "pitch texture layout: %#x bytes a row, %#llx bytes", stride, (unsigned long long)t.L.size);
    uint16_t *src = (uint16_t *)m;   // the texels as a tight buffer, 64 bytes a row
    for (int i = 0; i < PT_W * PT_H * 4; i++) src[i] = (uint16_t)(i * 31 + 7);
    memset(t.mem, 0, t.L.size);

    static _Alignas(8) uint8_t stream[512];
    uint8_t *p = put(stream, OP_BEGIN, NULL, 0);
    p_copy_b2t up;
    memset(&up, 0, sizeof up);
    up.src = (uint64_t)(uintptr_t)m, up.tex = &t, up.r = (NVNcopyRegion){0, 0, 0, PT_W, PT_H, 1};
    p = put(p, OP_COPY_B2T, &up, sizeof up);
    p = put(p, OP_END, NULL, 0);
    CHECK(p <= stream + sizeof stream, "pitch op stream overflow");
    uint64_t handle = (uint64_t)(uintptr_t)stream;
    uint64_t f = b->submit(&handle, 1);
    CHECK(b->fence_wait(f, 5000000000ull), "fence_wait of the pitch submission timed out");
    b->cpu_synced(f);   // as nvnSyncWait after its wait
    int y = 0;
    while (y < PT_H && !memcmp(t.mem + (size_t)y * stride, src + (size_t)y * PT_W * 4, PT_W * 8)) y++;
    uint16_t got = y < PT_H ? *(const uint16_t *)(t.mem + (size_t)y * stride) : 0;
    b->texture_release(&t);   // before the check: a failed probe leaves nothing allocated for the shutdown
    b->pool_fini(&pool);
    CHECK(y == PT_H, "row %d of the pitch texture's storage does not hold what the GPU copied into it (first word %#x, "
          "expected %#x)", y, got, src[(size_t)y * PT_W * 4]);
    *bytes = PT_W * PT_H * 8;
    return 0;
}

static int test_copy_mips(const GfxBackend *b, uint8_t *guest) {
    pool_t pool = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0x800000, .size = 0x100000,
                   .game_mem = guest + 0x800000};
    CHECK(b->pool_init(&pool), "pool_init for the mip-copy part");
    static tex_t t;
    init_tex(&t, &pool, 0x40000, NVN_FORMAT_RGB_DXT1_SRGB);
    t.d.width = t.d.height = 512;
    t.d.levels = 10;
    nvn_tex_layout(&t.d, &t.L);
    uint64_t cpu_mip = nvn_tex_level_offset(&t.d, 5), gpu_mip = nvn_tex_level_offset(&t.d, 6);
    CHECK(t.L.size > (64u << 10) && t.L.size <= 0xc0000 && (cpu_mip >> 12) == (gpu_mip >> 12),
          "the copy should use the level worker and the two mips should share a page");
    memset(t.mem, 0xab, t.L.size);
    memset(pool.mem, 0x98, 128);
    for (unsigned i = 0; i < 32; i++) pool.mem[256 + i] = (uint8_t)(i * 13 + 7);
    static _Alignas(8) uint8_t stream[512];
    uint8_t *p = put(stream, OP_BEGIN, NULL, 0);
    p_copy_b2t copy = {
        .src = (uint64_t)(uintptr_t)pool.mem, .tex = &t, .view = {.set_levels = 1, .base_level = 5},
        .has_view = 1, .r = {0, 0, 0, 16, 16, 1}};
    p = put(p, OP_COPY_B2T, &copy, sizeof copy);
    copy.src += 256;
    copy.view.base_level = 6;
    copy.r.width = copy.r.height = 8;
    p = put(p, OP_COPY_B2T, &copy, sizeof copy);
    put(p, OP_END, NULL, 0);

    // Queue the CPU rewrite ahead of the readback callbacks for this fence. The other mip's bytes must still
    // reach the guest before CPU synchronization returns, even though its page now has a CPU write.
    static WordWrite cpu_write;
    cpu_write = (WordWrite){(volatile uint32_t *)(t.mem + cpu_mip), 0x079d4a3bu};
    uint64_t handle = (uint64_t)(uintptr_t)stream, expected = b->fence_queued() + 1;
    vk_completion_add(expected, write_word, &cpu_write);
    uint64_t fence = b->submit(&handle, 1);
    CHECK(fence == expected && b->fence_wait(fence, 5000000000ull), "fence_wait of the mip-copy part");
    b->cpu_synced(fence);

    uint8_t gpu_bytes[32];
    int gpu_ok = !nvn_deswizzle(&t.d, 6, 0, t.mem, gpu_bytes, 16) &&
                 !memcmp(gpu_bytes, pool.mem + 256, sizeof gpu_bytes);
    int cpu_ok = *cpu_write.word == cpu_write.value && t.mem[0] == 0xab;
    b->texture_release(&t);
    b->pool_fini(&pool);
    CHECK(gpu_ok && cpu_ok, "mip copies did not preserve the later CPU write or publish the neighbouring GPU mip");
    printf("probe-vkexec: mip-copy part passed (BC1 copies followed by a CPU write to a shared page)\n");
    return 0;
}

// A texture in a physical pool's memory that nothing wrote reads zero, as Switch pool memory starts zeroed
// (ORBITALS_FIX_ZERO; the driver may return zeros without it, then this is a guard).
static int test_zero(const GfxBackend *b, uint8_t *guest, int *bytes) {
    pool_t phys = {.magic = NVN_POOL_MAGIC, .flags = 0x189, .mem = (uint8_t *)(uintptr_t)RT_GPU_VA_BASE, .size = 0x100000,
                   .game_mem = guest + 0xA00000};
    pool_t cpu = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0x800000, .size = 0x100000, .game_mem = guest + 0x800000};
    CHECK(b->pool_init(&phys), "pool_init of a physical pool");
    CHECK(b->pool_init(&cpu), "pool_init of a CPU-visible pool for the zero part");
    static tex_t t;
    init_tex(&t, &phys, 0, NVN_FORMAT_RGBA8);
    t.d.width = 64, t.d.height = 64;
    nvn_tex_layout(&t.d, &t.L);
    t.serial = 301;
    memset(cpu.mem, 0xab, 64 * 64 * 4);
    static _Alignas(8) uint8_t stream[512];
    uint8_t *p = put(stream, OP_BEGIN, NULL, 0);
    p_copy_b2t down;
    memset(&down, 0, sizeof down);
    down.src = (uint64_t)(uintptr_t)cpu.mem, down.tex = &t, down.r = (NVNcopyRegion){0, 0, 0, 64, 64, 1};
    p = put(p, OP_COPY_T2B, &down, sizeof down);
    CHECK(xf_submit(b, stream, p), "fence_wait of the zero submission timed out");
    for (int i = 0; i < 64 * 64 * 4; i++) CHECK(!cpu.mem[i], "unwritten texel byte %d of a physical-pool texture is %02x", i, cpu.mem[i]);
    b->texture_release(&t);
    b->pool_fini(&cpu);
    b->pool_fini(&phys);
    *bytes = 64 * 64 * 4;
    return 0;
}

// ClearBuffer / ReportValue (OP_CLEAR_BUF), Downsample (a linear OP_COPY_T2T to half size) and the stencil view
// aspect. Fills: 64 bytes in a CPU-visible pool, a 4-byte report over the first word in the same submission (GPU order:
// the report wins), and 64 bytes in a CPU-invisible physical pool copied out with COPY_B2B. Downsample: a 64x64 RGBA8
// texture to 32x32, each texel the 2x2 average within 1. Stencil: views of a D24S8 texture pick the stencil aspect in
// STENCIL mode and depth otherwise, and a stencil-aspect sampled view of the image is created.
static int test_nvnx(const GfxBackend *b, uint8_t *guest, int *bytes) {
    pool_t cpu = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0x800000, .size = 0x100000, .game_mem = guest + 0x800000};
    pool_t phys = {.magic = NVN_POOL_MAGIC, .flags = 0x189, .mem = (uint8_t *)(uintptr_t)RT_GPU_VA_BASE, .size = 0x100000,
                   .game_mem = guest + 0xA00000};
    CHECK(b->pool_init(&cpu) && b->pool_init(&phys), "pool_init of the nvnx pools");
    uint8_t *m = cpu.mem;
    memset(m, 0x11, 0x400);
    static tex_t src, dst;
    init_tex(&src, &cpu, 0x40000, NVN_FORMAT_RGBA8);
    src.d.width = 64, src.d.height = 64, src.serial = 401;
    nvn_tex_layout(&src.d, &src.L);
    init_tex(&dst, &cpu, 0x60000, NVN_FORMAT_RGBA8);
    dst.d.width = 32, dst.d.height = 32, dst.serial = 402;
    nvn_tex_layout(&dst.d, &dst.L);
    CHECK(src.L.size <= 0x20000 && dst.L.size <= 0x20000, "downsample textures exceed their pool slots");
    uint8_t *img = m + 0x1000, *out = m + 0x8000;
    for (int i = 0; i < 64 * 64 * 4; i++) img[i] = (uint8_t)((i * 37 + (i >> 8) * 11) & 0xff);
    memset(out, 0, 32 * 32 * 4);

    static _Alignas(8) uint8_t stream[2048];
    uint8_t *p = put(stream, OP_BEGIN, NULL, 0);
    const p_clear_buf f1 = {(uint64_t)(uintptr_t)m, 64, 0xdeadbeefu, 0}, rv = {(uint64_t)(uintptr_t)m, 4, 0x1234u, 0};
    p = put(p, OP_CLEAR_BUF, &f1, sizeof f1);
    p = put(p, OP_CLEAR_BUF, &rv, sizeof rv);
    const p_clear_buf f2 = {RT_GPU_VA_BASE + 0x100, 64, 0xa5a5a5a5u, 0};
    p = put(p, OP_CLEAR_BUF, &f2, sizeof f2);
    const p_copy_b2b back = {RT_GPU_VA_BASE + 0x100, (uint64_t)(uintptr_t)(m + 0x200), 64};
    p = put(p, OP_COPY_B2B, &back, sizeof back);
    p_copy_b2t up;
    memset(&up, 0, sizeof up);
    up.src = (uint64_t)(uintptr_t)img, up.tex = &src, up.r = (NVNcopyRegion){0, 0, 0, 64, 64, 1};
    p = put(p, OP_COPY_B2T, &up, sizeof up);
    p_copy_t2t ds;   // as nvnCommandBufferDownsample records it
    memset(&ds, 0, sizeof ds);
    ds.src = &src, ds.dst = &dst, ds.sr = (NVNcopyRegion){0, 0, 0, 64, 64, 1}, ds.dr = (NVNcopyRegion){0, 0, 0, 32, 32, 1};
    ds.flags = NVN_COPY_FLAGS_LINEAR_FILTER_BIT;
    p = put(p, OP_COPY_T2T, &ds, sizeof ds);
    p_copy_b2t down;
    memset(&down, 0, sizeof down);
    down.src = (uint64_t)(uintptr_t)out, down.tex = &dst, down.r = (NVNcopyRegion){0, 0, 0, 32, 32, 1};
    p = put(p, OP_COPY_T2B, &down, sizeof down);
    CHECK(xf_submit(b, stream, p), "fence_wait of the nvnx submission timed out");

    uint32_t w0;
    memcpy(&w0, m, 4);
    CHECK(w0 == 0x1234u, "ReportValue word after the fill is %#x", w0);
    for (int i = 1; i < 16; i++) {
        uint32_t w;
        memcpy(&w, m + 4 * i, 4);
        CHECK(w == 0xdeadbeefu, "ClearBuffer word %d is %#x", i, w);
    }
    CHECK(m[64] == 0x11, "ClearBuffer wrote past its 64 bytes (%02x)", m[64]);
    for (int i = 0; i < 64; i++) CHECK(m[0x200 + i] == 0xa5, "physical-pool fill byte %d is %02x", i, m[0x200 + i]);
    int worst = 0;
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
            for (int ch = 0; ch < 4; ch++) {
                int sum = 0;
                for (int dy = 0; dy < 2; dy++)
                    for (int dx = 0; dx < 2; dx++) sum += img[((2 * y + dy) * 64 + 2 * x + dx) * 4 + ch];
                int d = abs(out[(y * 32 + x) * 4 + ch] - (sum + 2) / 4);
                if (d > worst) worst = d;
            }
    CHECK(worst <= 1, "downsampled texel off the 2x2 average by %d", worst);

    static tex_t dsx;
    init_tex(&dsx, &cpu, 0x80000, NVN_FORMAT_DEPTH24_STENCIL8);
    dsx.d.width = 64, dsx.d.height = 64, dsx.serial = 403;
    nvn_tex_layout(&dsx.d, &dsx.L);
    const VkTexImage *di = vk_texture_get(&dsx);
    CHECK(di && (di->aspect & VK_IMAGE_ASPECT_STENCIL_BIT) && (di->aspect & VK_IMAGE_ASPECT_DEPTH_BIT), "D24S8 image with both aspects");
    view_t sv, dv;
    memset(&sv, 0, sizeof sv), memset(&dv, 0, sizeof dv);
    sv.set_dsmode = 1, sv.dsmode = NVN_TEXTURE_DEPTH_STENCIL_MODE_STENCIL;
    dv.set_dsmode = 1, dv.dsmode = NVN_TEXTURE_DEPTH_STENCIL_MODE_DEPTH;
    CHECK(vk_exec_view_aspect(di, &sv, 1) == VK_IMAGE_ASPECT_STENCIL_BIT && vk_exec_view_aspect(di, &dv, 1) == VK_IMAGE_ASPECT_DEPTH_BIT &&
              vk_exec_view_aspect(di, &sv, 0) == VK_IMAGE_ASPECT_DEPTH_BIT, "view aspects of a D24S8 texture");
    VkImageViewCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = di->image,
                                .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = di->format,
                                .subresourceRange = {VK_IMAGE_ASPECT_STENCIL_BIT, 0, 1, 0, 1}};
    VkImageView view = VK_NULL_HANDLE;
    CHECK(vkCreateImageView(vk_ctx()->device, &ci, NULL, &view) == VK_SUCCESS, "stencil-aspect view of the D24S8 image");
    vkDestroyImageView(vk_ctx()->device, view, NULL);
    b->texture_release(&src);
    b->texture_release(&dst);
    b->texture_release(&dsx);
    b->pool_fini(&cpu);
    b->pool_fini(&phys);
    *bytes = 64 + 64 + 32 * 32 * 4;
    return 0;
}

// VRAM mirror (vk_memory.c; skipped in import mode): a pool given its mirror as on a first buffer use, after which
// buffer copies and fills read and write the mirror. The first use copies the whole pool; CPU writes between
// submissions reach the mirror through write watch; GPU writes reach guest memory by the fence, and only the bytes
// written: CPU bytes beside a GPU fill keep their values.
static int test_mirror(const GfxBackend *b, uint8_t *guest, int *bytes) {
    *bytes = 0;
    if (!vk_mirror_on) return 0;
    pool_t pool = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0xC00000, .size = 0x100000,
                   .game_mem = guest + 0xC00000};
    CHECK(b->pool_init(&pool), "pool_init of a CPU-visible pool for the mirror part");
    uint8_t *m = pool.mem;
    for (int i = 0; i < 4096; i++) m[i] = (uint8_t)(i * 13 + 1);
    memset(m + 0x1000, 0xEE, 0x5000);
    CHECK(vk_mem_mirror_probe((uint64_t)(uintptr_t)m), "the pool got no VRAM mirror");
    static _Alignas(8) uint8_t stream[1024];
    uint64_t a = (uint64_t)(uintptr_t)m;
    // 1: B2B in the mirror after its first-use copy, and a fill; both written back.
    uint8_t *p = put(stream, OP_BEGIN, NULL, 0);
    const p_copy_b2b c1 = {a, a + 0x1000, 4096};
    const p_clear_buf f1 = {a + 0x2000, 0x800, 0x5a5a5a5au, 0};
    p = put(p, OP_COPY_B2B, &c1, sizeof c1);
    p = put(p, OP_CLEAR_BUF, &f1, sizeof f1);
    CHECK(xf_submit(b, stream, p), "fence_wait of the first mirror submission timed out");
    for (int i = 0; i < 4096; i++) CHECK(m[0x1000 + i] == m[i], "mirror B2B byte %d is %02x, expected %02x", i, m[0x1000 + i], m[i]);
    for (int i = 0; i < 0x800; i++) CHECK(m[0x2000 + i] == 0x5a, "mirror fill byte %d is %02x", i, m[0x2000 + i]);
    for (int i = 0x800; i < 0x1000; i++) CHECK(m[0x2000 + i] == 0xEE, "byte %#x past the mirror fill is %02x", i, m[0x2000 + i]);
    // 2: the CPU rewrites the source; the next submission copies the new bytes.
    for (int i = 0; i < 4096; i++) m[i] = (uint8_t)(i * 7 + 5);
    p = put(stream, OP_BEGIN, NULL, 0);
    const p_copy_b2b c2 = {a, a + 0x3000, 4096};
    p = put(p, OP_COPY_B2B, &c2, sizeof c2);
    CHECK(xf_submit(b, stream, p), "fence_wait of the second mirror submission timed out");
    for (int i = 0; i < 4096; i++)
        CHECK(m[0x3000 + i] == m[i], "B2B byte %d after a CPU write is %02x, expected %02x (write not mirrored)", i,
              m[0x3000 + i], m[i]);
    // 3: CPU bytes in the page of a GPU fill, written before the submission, survive the write-back.
    memset(m + 0x4000, 0x11, 0x800);
    p = put(stream, OP_BEGIN, NULL, 0);
    const p_clear_buf f3 = {a + 0x4800, 0x800, 0x77777777u, 0};
    p = put(p, OP_CLEAR_BUF, &f3, sizeof f3);
    CHECK(xf_submit(b, stream, p), "fence_wait of the third mirror submission timed out");
    for (int i = 0; i < 0x800; i++) CHECK(m[0x4000 + i] == 0x11, "CPU byte %#x beside a fill is %02x", i, m[0x4000 + i]);
    for (int i = 0; i < 0x800; i++) CHECK(m[0x4800 + i] == 0x77, "fill byte %#x is %02x", i, m[0x4800 + i]);
    b->pool_fini(&pool);
    *bytes = 4096 + 0x1000 + 4096 + 0x1000;
    return 0;
}

// ORBITALS_RTSTATS (diag/vk_rtstats.c), on for this part only, every frame: an RGBA16F target cleared to grey with a NaN
// rectangle cleared in a pass breaks the nan rule and not the constant one; the same target cleared twice to grey
// breaks the constant one. Each rule is counted from what the part adds.
static int test_rtstats(const GfxBackend *b, uint8_t *guest) {
    pool_t pool = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0xE00000, .size = 0x100000,
                   .game_mem = guest + 0xE00000};
    CHECK(b->pool_init(&pool), "pool_init of a CPU-visible pool for the rtstats part");
    static tex_t t;
    init_tex(&t, &pool, 0, NVN_FORMAT_RGBA16F);
    t.serial = 501;
    CHECK(t.L.size <= 0x100000, "rtstats texture exceeds its pool");
    vk_rtstats_every(1);
    uint64_t nan0 = vk_rtstats_hits(VK_RTSTATS_NAN), inf0 = vk_rtstats_hits(VK_RTSTATS_INF);
    uint64_t const0 = vk_rtstats_hits(VK_RTSTATS_CONST);
    for (int k = 0; k < 2; k++) {   // 0: NaN rectangle, 1: grey everywhere
        static _Alignas(8) uint8_t stream[1024];
        uint8_t *p = put(stream, OP_BEGIN, NULL, 0);
        p_set_rt rt;
        memset(&rt, 0, sizeof rt);
        rt.n = 1, rt.color[0] = &t;
        p = put(p, OP_SET_RT, &rt, sizeof rt);
        const p_clear_color grey = {0, 0xf, {0.5f, 0.5f, 0.5f, 1.0f}}, nan = {0, 0xf, {NAN, NAN, NAN, NAN}};
        p = put(p, OP_CLEAR_COLOR, &grey, sizeof grey);   // outside a pass: not checked
        const p_scissor sc = {SC_X, SC_Y, SC_W, SC_H}, full = {0, 0, 1 << 20, 1 << 20};
        p = put(p, OP_SCISSOR, &sc, sizeof sc);
        p = put(p, OP_CLEAR_COLOR, k ? &grey : &nan, sizeof grey);   // in a pass, checked at its end
        p = put(p, OP_SCISSOR, &full, sizeof full);
        CHECK(xf_submit(b, stream, p), "fence_wait of rtstats submission %d timed out", k);
        vk_rtstats_flush();
        uint64_t dn = vk_rtstats_hits(VK_RTSTATS_NAN) - nan0, dc = vk_rtstats_hits(VK_RTSTATS_CONST) - const0;
        CHECK(dn == 1 && dc == (uint64_t)k, "after submission %d: nan rule hit %llu times, constant %llu (expected 1, %d)",
              k, (unsigned long long)dn, (unsigned long long)dc, k);
    }
    CHECK(vk_rtstats_hits(VK_RTSTATS_INF) == inf0, "inf rule hit on targets without an infinity");
    b->texture_release(&t);
    b->pool_fini(&pool);
    return 0;
}

// ---- depth bounds part: NVN's SetDepthBounds (nvn_api_state.c, OP_DEPTH_BOUNDS) as the replay applies it.
// CPU: the op reaches the draw state (vk_exec_state_op), bounds clamped to [0, 1]. GPU: a D32 attachment holds 0.25 in
// its left half and 0.75 in its right half (stored depth, cleared in the pass); a full-target triangle without depth test
// writes magenta with vk_pipeline_set_dynamic's state, bounds [0.2, 0.3]: only the left half passes. With the test off
// both halves pass. Every vkCmd* goes through the recorder thread (rec_begin, as vk_sync.c brackets the replay's parts),
// and the sequence runs again in a second command buffer, where the state must be set anew. The pipeline lists the
// replay's dynamic states (vk_pipeline_dynamic_states) except vertex input: the triangle has no attributes.
#define DB_W 64
#define DB_H 32
#define DB_MAGENTA 0xffff00ffu   // solid.frag's (1, 0, 1, 1) in RGBA8, little-endian

static int db_state_ops(void) {
    static VkExec ex;
    memset(&ex, 0, sizeof ex);
    vk_pipe_state_defaults(&ex.pipe);
    CHECK(!ex.pipe.depth_bounds_on && ex.pipe.depth_bounds[0] == 0.0f && ex.pipe.depth_bounds[1] == 1.0f,
          "default depth bounds are {%d, %g, %g}, expected off, [0, 1]", ex.pipe.depth_bounds_on, ex.pipe.depth_bounds[0],
          ex.pipe.depth_bounds[1]);
    const p_depth_bounds game = {1, 7.14286e-05f, 0.000357041f}, wide = {1, -0.5f, 2.0f}, off = {0, 0.2f, 0.3f};
    CHECK(vk_exec_state_op(&ex, OP_DEPTH_BOUNDS, &game) == 1, "OP_DEPTH_BOUNDS is not a state op of the replay");
    CHECK(ex.pipe.depth_bounds_on && ex.pipe.depth_bounds[0] == game.lo && ex.pipe.depth_bounds[1] == game.hi,
          "the game's range reached the draw state as {%d, %g, %g}", ex.pipe.depth_bounds_on, ex.pipe.depth_bounds[0],
          ex.pipe.depth_bounds[1]);
    vk_exec_state_op(&ex, OP_DEPTH_BOUNDS, &wide);
    CHECK(ex.pipe.depth_bounds[0] == 0.0f && ex.pipe.depth_bounds[1] == 1.0f, "[-0.5, 2] was not clamped: [%g, %g]",
          ex.pipe.depth_bounds[0], ex.pipe.depth_bounds[1]);
    vk_exec_state_op(&ex, OP_DEPTH_BOUNDS, &off);
    CHECK(!ex.pipe.depth_bounds_on, "the test stayed on after SetDepthBounds(false)");
    return 0;
}

typedef struct { VkImage img; VmaAllocation a; VkImageView view; } DbImg;

static int db_image(VkCtx *c, VkFormat f, VkImageUsageFlags usage, VkImageAspectFlags aspect, DbImg *o) {
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = f,
                            .extent = {DB_W, DB_H, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                            .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    if (vmaCreateImage(c->vma, &ci, &ai, &o->img, &o->a, NULL) != VK_SUCCESS) return 0;
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = o->img,
                                .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = f, .subresourceRange = {aspect, 0, 1, 0, 1}};
    return vkCreateImageView(c->device, &vi, NULL, &o->view) == VK_SUCCESS;
}

static VkPipeline db_pipeline(VkCtx *c, VkPipelineLayout layout, VkShaderModule vm, VkShaderModule fm) {
    const VkDynamicState *all;
    int n_all = vk_pipeline_dynamic_states(&all);
    VkDynamicState dyn[64];
    uint32_t n = 0;
    for (int i = 0; i < n_all && n < 64; i++)
        if (all[i] != VK_DYNAMIC_STATE_VERTEX_INPUT_EXT && all[i] != VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE) dyn[n++] = all[i];
    const VkFormat cf = VK_FORMAT_R8G8B8A8_UNORM;
    VkPipelineRenderingCreateInfo ri = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1,
                                        .pColorAttachmentFormats = &cf, .depthAttachmentFormat = VK_FORMAT_D32_SFLOAT};
    VkPipelineShaderStageCreateInfo st[2] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vm, .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fm, .pName = "main"}};
    VkPipelineVertexInputStateCreateInfo vin = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                                 .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                                 .polygonMode = VK_POLYGON_MODE_FILL, .lineWidth = 1.0f};
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                               .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineDepthStencilStateCreateInfo ds = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
                                                .maxDepthBounds = 1.0f};
    VkPipelineColorBlendAttachmentState cba = {.colorWriteMask = 0xf};
    VkPipelineColorBlendStateCreateInfo cb = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                              .attachmentCount = 1, .pAttachments = &cba};
    VkPipelineDynamicStateCreateInfo dy = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                                           .dynamicStateCount = n, .pDynamicStates = dyn};
    VkGraphicsPipelineCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .pNext = &ri, .stageCount = 2,
                                       .pStages = st, .pVertexInputState = &vin, .pInputAssemblyState = &ia,
                                       .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms,
                                       .pDepthStencilState = &ds, .pColorBlendState = &cb, .pDynamicState = &dy,
                                       .layout = layout};
    VkPipeline p = VK_NULL_HANDLE;
    if (vkCreateGraphicsPipelines(c->device, VK_NULL_HANDLE, 1, &pi, NULL, &p) != VK_SUCCESS) return VK_NULL_HANDLE;
    return p;
}

static void db_barrier(VkCommandBuffer cb) {   // everything before, everything after (the images stay GENERAL)
    VkMemoryBarrier2 mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                           .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT, .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                           .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
    VkDependencyInfo di = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &mb};
    vkCmdPipelineBarrier2(cb, &di);
}

// One command buffer: the pass with the test on, then off; the colour and depth of each copied to rb (4 slices of
// DB_W x DB_H x 4 bytes: colour on, depth on, colour off, depth off).
static void db_record(VkCommandBuffer cb, VkPipeline pipe, const DbImg *col, const DbImg *dep, VkBuffer rb, int fresh) {
    rec_begin(cb);   // the replay's path: the recorder thread makes these calls in order
    if (fresh) {
        VkImageMemoryBarrier2 ib[2];
        for (int i = 0; i < 2; i++)
            ib[i] = (VkImageMemoryBarrier2){.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
                                            .srcStageMask = VK_PIPELINE_STAGE_2_NONE,
                                            .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                            .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
                                            .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_GENERAL,
                                            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = i ? dep->img : col->img,
                                            .subresourceRange = {i ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        VkDependencyInfo di = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 2, .pImageMemoryBarriers = ib};
        vkCmdPipelineBarrier2(cb, &di);
    }
    for (int k = 0; k < 2; k++) {   // 0: test on, 1: off
        VkRenderingAttachmentInfo ca = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = col->view,
                                        .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                        .storeOp = VK_ATTACHMENT_STORE_OP_STORE};
        VkRenderingAttachmentInfo da = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = dep->view,
                                        .imageLayout = VK_IMAGE_LAYOUT_GENERAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                        .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .clearValue.depthStencil = {0.75f, 0}};
        VkRenderingInfo ri = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, {DB_W, DB_H}}, .layerCount = 1,
                              .colorAttachmentCount = 1, .pColorAttachments = &ca, .pDepthAttachment = &da};
        vkCmdBeginRendering(cb, &ri);
        // the stored depth of the left half: 0.25 (the right half keeps the pass's 0.75)
        VkClearAttachment cl = {.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .clearValue.depthStencil = {0.25f, 0}};
        VkClearRect cr = {{{0, 0}, {DB_W / 2, DB_H}}, 0, 1};
        vkCmdClearAttachments(cb, 1, &cl, 1, &cr);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        VkPipeState s;
        vk_pipe_state_defaults(&s);
        s.color_fmt[0] = NVN_FORMAT_RGBA8;
        s.ds.dt = 0, s.ds.dw = 0;   // no depth test, no depth write: the bounds alone decide
        s.depth_bounds_on = k == 0, s.depth_bounds[0] = 0.2f, s.depth_bounds[1] = 0.3f;
        vk_pipeline_set_dynamic(cb, &s);
        // what the replay sets itself (vk.h, vk_pipeline_set_dynamic)
        VkViewport v = {0, 0, DB_W, DB_H, 0, 1};
        VkRect2D sc = {{0, 0}, {DB_W, DB_H}};
        vkCmdSetViewportWithCount(cb, 1, &v);
        vkCmdSetScissorWithCount(cb, 1, &sc);
        vkCmdSetDepthBias(cb, 0, 0, 0);
        vkCmdSetBlendConstants(cb, (const float[4]){0, 0, 0, 0});
        vkCmdSetStencilCompareMask(cb, VK_STENCIL_FACE_FRONT_AND_BACK, 0xff);
        vkCmdSetStencilWriteMask(cb, VK_STENCIL_FACE_FRONT_AND_BACK, 0xff);
        vkCmdSetStencilReference(cb, VK_STENCIL_FACE_FRONT_AND_BACK, 0);
        vkCmdDraw(cb, 3, 1, 0, 0);
        vkCmdEndRendering(cb);
        db_barrier(cb);
        VkBufferImageCopy bc = {.bufferOffset = (VkDeviceSize)(2 * k) * DB_W * DB_H * 4,
                                .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {DB_W, DB_H, 1}};
        vkCmdCopyImageToBuffer(cb, col->img, VK_IMAGE_LAYOUT_GENERAL, rb, 1, &bc);
        bc.bufferOffset += (VkDeviceSize)DB_W * DB_H * 4, bc.imageSubresource.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        vkCmdCopyImageToBuffer(cb, dep->img, VK_IMAGE_LAYOUT_GENERAL, rb, 1, &bc);
        db_barrier(cb);
    }
    rec_end();
}

static int db_check(const uint8_t *m, int run) {
    for (int k = 0; k < 2; k++) {
        const uint32_t *px = (const uint32_t *)(const void *)(m + (size_t)(2 * k) * DB_W * DB_H * 4);
        const float *dp = (const float *)(const void *)(m + (size_t)(2 * k + 1) * DB_W * DB_H * 4);
        for (int y = 0; y < DB_H; y++)
            for (int x = 0; x < DB_W; x++) {
                int left = x < DB_W / 2;
                float dwant = left ? 0.25f : 0.75f;
                uint32_t want = k == 1 || left ? DB_MAGENTA : 0;
                CHECK(dp[y * DB_W + x] == dwant, "depth bounds, command buffer %d, test %s: stored depth (%d,%d) is %g, expected %g",
                      run, k ? "off" : "on", x, y, dp[y * DB_W + x], dwant);
                CHECK(px[y * DB_W + x] == want, "depth bounds, command buffer %d, test %s [0.2, 0.3]: texel (%d,%d) over stored "
                      "depth %g is %08x, expected %08x", run, k ? "off" : "on", x, y, dwant, px[y * DB_W + x], want);
            }
    }
    return 0;
}

// 1 failed, 0 passed, -1 skipped (no depthBounds feature: the CPU part still ran)
static int test_depth_bounds(void) {
    if (db_state_ops()) return 1;
    if (!vk_pipeline_depth_bounds_dynamic()) return -1;
    VkCtx *c = vk_ctx();
    CHECK(c, "no Vulkan device for the depth bounds part");
    DbImg col = {0}, dep = {0};
    CHECK(db_image(c, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT, &col) &&
              db_image(c, VK_FORMAT_D32_SFLOAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, &dep),
          "depth bounds: the RGBA8 and D32 attachments could not be made");
    VkShaderModuleCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof hdr_fullscreen_spv,
                                   .pCode = hdr_fullscreen_spv};
    VkShaderModuleCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof solid_spv,
                                   .pCode = solid_spv};
    VkShaderModule vm = VK_NULL_HANDLE, fm = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipelineLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    CHECK(vkCreateShaderModule(c->device, &vi, NULL, &vm) == VK_SUCCESS &&
              vkCreateShaderModule(c->device, &fi, NULL, &fm) == VK_SUCCESS &&
              vkCreatePipelineLayout(c->device, &li, NULL, &layout) == VK_SUCCESS,
          "depth bounds: shader modules or pipeline layout");
    VkPipeline pipe = db_pipeline(c, layout, vm, fm);
    CHECK(pipe, "depth bounds: the pipeline with the replay's dynamic states could not be made");
    VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = (VkDeviceSize)4 * DB_W * DB_H * 4,
                             .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST,
                                  .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT};
    VkBuffer rb;
    VmaAllocation ra;
    VmaAllocationInfo info;
    CHECK(vmaCreateBuffer(c->vma, &bi, &ai, &rb, &ra, &info) == VK_SUCCESS, "depth bounds: readback buffer");
    int bad = 0;
    for (int run = 0; run < 2 && !bad; run++) {   // run 1: another command buffer, the state set again
        memset(info.pMappedData, 0xcd, (size_t)bi.size);
        vmaFlushAllocation(c->vma, ra, 0, VK_WHOLE_SIZE);
        db_record(vk_upload_begin(), pipe, &col, &dep, rb, run == 0);
        vk_upload_end();
        vk_upload_flush(1);
        vmaInvalidateAllocation(c->vma, ra, 0, VK_WHOLE_SIZE);
        bad = db_check(info.pMappedData, run);
    }
    vkDeviceWaitIdle(c->device);
    vmaDestroyBuffer(c->vma, rb, ra);
    vkDestroyPipeline(c->device, pipe, NULL);
    vkDestroyPipelineLayout(c->device, layout, NULL);
    vkDestroyShaderModule(c->device, vm, NULL), vkDestroyShaderModule(c->device, fm, NULL);
    vkDestroyImageView(c->device, col.view, NULL), vkDestroyImageView(c->device, dep.view, NULL);
    vmaDestroyImage(c->vma, col.img, col.a), vmaDestroyImage(c->vma, dep.img, dep.a);
    return bad;
}

// ---- texel copy part: a uniform texel buffer whose backing offset is off minTexelBufferOffsetAlignment (vk_exec_bind.c
// texel_gpu_copy). A compute program of the probe's own (runtime/shaders/probe_texel_read.comp, prepared into a folder
// that ORBITALS_SPIRV names) reads 64 R32UI texels through the replay's binding path and stores them in a storage
// buffer. In one submission: the CPU leaves A in the source, a GPU copy writes B there, a dispatch reads it, a second
// dispatch reads the same handle again, a GPU copy writes C, a third dispatch reads it. Reads must give B, B, C: a copy
// made by the CPU at record time gives A, a copy kept too long gives B for the third. Then the same on device memory (a
// physical pool), where such a binding used to get the zero view.
#define TX_N 64
#define TX_TEX_ID 0x777
static char tx_dir[1024];
static uint64_t tx_align;   // minTexelBufferOffsetAlignment, kept for the summary (printed after the device is gone)

// Writes the program's prepared shader (<key>.spv, <key>.res.json) into tx_dir; 0 when it cannot.
static int tx_prepare(const uint8_t *ctl, const uint32_t *code) {
    uint8_t key[32];
    nvn2_program_key(ctl, (const uint8_t *)code, key);
    char hex[65], path[1200];
    for (int i = 0; i < 32; i++) snprintf(hex + 2 * i, 3, "%02x", key[i]);
    plat_file_mkdir_p(tx_dir);
    // the texture at handle word 8 (byte 0x20: texture slot 0), the storage buffer at c0 0x310 (storage slot 0), written
    static const char res[] = "{\"stage\":\"cs\",\"cbufs\":[],"
                              "\"sbufs\":[{\"binding\":2,\"slot\":0,\"cb_slot\":0,\"cb_offset\":196,\"flags\":1}],"
                              "\"textures\":[{\"binding\":1,\"type\":2,\"cbuf_slot\":2,\"handle\":8}],\"images\":[]}";
    snprintf(path, sizeof path, "%s/%s.res.json", tx_dir, hex);
    if (!plat_file_write(path, res, sizeof res - 1)) return 0;
    snprintf(path, sizeof path, "%s/%s.spv", tx_dir, hex);
    return plat_file_write(path, probe_texel_read_spv, sizeof probe_texel_read_spv);
}

// One submission over the source at src (a GPU address of tex's pool); B and C at bsrc, csrc; outputs at out + 0x100 * k.
static int tx_run(const GfxBackend *b, const char *what, pool_t *pool, uint64_t src, uint64_t bsrc, uint64_t csrc,
                  uint64_t out, const prog_t *prog, int cpu_a) {
    static tex_t t;
    memset(&t, 0, sizeof t);
    t.magic = NVN_TEX_MAGIC;
    t.d.target = NVN_TEXTURE_TARGET_BUFFER, t.d.format = NVN_FORMAT_R32UI, t.d.width = TX_N;
    t.d.height = t.d.depth = t.d.levels = 1;
    t.pool = pool, t.mem = (uint8_t *)(uintptr_t)src, t.off = (int64_t)(src - (uint64_t)(uintptr_t)pool->mem);
    t.serial = 0x7770 + (uint64_t)cpu_a;
    b->texture_register(TX_TEX_ID, &t, NULL);
    // A first submission uses the pools as buffers, as the game's are from its first frames: a CPU-visible pool gets its
    // VRAM mirror there (discrete GPUs). Made in the test's own submission instead, the mirror was filled by the part's
    // prologue, before the copy that writes B ran into the imported buffer (VK_MEM_PICK makes no mirror), and the read
    // saw A (RTX 4080, 02/12/2026): the mirror's first use, not the texel copy.
    static _Alignas(8) uint8_t warm[2048];
    uint8_t *w = put(warm, OP_BEGIN, NULL, 0);
    const p_bind_program wp = {prog, NVN_SHADER_STAGE_COMPUTE_BIT};
    w = put(w, OP_BIND_PROGRAM, &wp, sizeof wp);
    static p_bind_handles wt;
    memset(&wt, 0, sizeof wt);
    wt.stage = 5, wt.first = 0, wt.n = 1, wt.h[0] = TX_TEX_ID;
    w = put(w, OP_BIND_TEX, &wt, sizeof wt);
    const p_bind_buf wo = {5, 0, out, 0x100};
    w = put(w, OP_BIND_SSBO, &wo, sizeof wo);
    const p_dispatch wd = {1, 1, 1};
    w = put(w, OP_DISPATCH, &wd, sizeof wd);
    CHECK(xf_submit(b, warm, w), "texel copy (%s): the warm-up submission timed out", what);
    if (cpu_a)
        for (int i = 0; i < TX_N; i++) {   // A: what a copy at record time would see
            uint32_t a = 0xA0000000u + (uint32_t)i;
            memcpy((uint8_t *)(uintptr_t)src + 4 * i, &a, 4);
        }
    uint8_t *om = (uint8_t *)(uintptr_t)out;
    memset(om, 0xee, 3 * 0x100);
    static _Alignas(8) uint8_t stream[8192];
    uint8_t *p = put(stream, OP_BEGIN, NULL, 0);
    const p_bind_program bp = {prog, NVN_SHADER_STAGE_COMPUTE_BIT};
    p = put(p, OP_BIND_PROGRAM, &bp, sizeof bp);
    static p_bind_handles bt;
    memset(&bt, 0, sizeof bt);
    bt.stage = 5, bt.first = 0, bt.n = 1, bt.h[0] = TX_TEX_ID;   // NVN stage 5: compute
    p = put(p, OP_BIND_TEX, &bt, sizeof bt);
    const p_copy_b2b wb = {bsrc, src, 4 * TX_N}, wc = {csrc, src, 4 * TX_N};
    const p_dispatch d = {1, 1, 1};
    p = put(p, OP_COPY_B2B, &wb, sizeof wb);   // the GPU writes B over A
    for (int k = 0; k < 3; k++) {
        if (k == 2) p = put(p, OP_COPY_B2B, &wc, sizeof wc);   // C between two reads of the same handle
        const p_bind_buf o = {5, 0, out + 0x100 * (uint64_t)k, 0x100};
        p = put(p, OP_BIND_SSBO, &o, sizeof o);
        p = put(p, OP_DISPATCH, &d, sizeof d);
    }
    CHECK(p + 8 <= stream + sizeof stream, "texel copy: op stream overflow");
    uint64_t handle = (uint64_t)(uintptr_t)stream;
    put(p, OP_END, NULL, 0);
    uint64_t f = b->submit(&handle, 1);
    CHECK(b->fence_wait(f, 5000000000ull), "texel copy (%s): fence_wait timed out", what);
    b->cpu_synced(f);
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < TX_N; i++) {
            uint32_t got, want = (k == 2 ? 0xC0000000u : 0xB0000000u) + (uint32_t)i;
            memcpy(&got, om + 0x100 * k + 4 * i, 4);
            CHECK(got == want, "texel copy (%s), read %d texel %d: %08x, expected %08x (%s)", what, k + 1, i, got, want,
                  got == 0xA0000000u + (uint32_t)i ? "the CPU's bytes: copied at record time"
                  : !got ? "zero: the zero view" : k == 2 && got == 0xB0000000u + (uint32_t)i ? "B: a copy kept past the write"
                  : got == 0xeeeeeeeeu ? "not written: the dispatch did not run" : "other");
        }
    return 0;
}

// 1 failed, 0 passed, -1 skipped (minTexelBufferOffsetAlignment 1: no offset is off it)
static int test_texel_gpu_copy(const GfxBackend *b, uint8_t *guest) {
    uint64_t align = tx_align = vk_ctx()->props.limits.minTexelBufferOffsetAlignment;
    if (align <= 1) return -1;
    uint64_t uoff = align / 2;   // not a multiple of the alignment
    static _Alignas(256) uint8_t ctl[0xd8];
    static const uint32_t code[12] = {0x11111110, 0x22222220, 0x33333330, 0x44444440, 0x55555550, 0x66666660,
                                      0x77777770, 0x88888880};   // not a shader header; a zero block ends the program
    memset(ctl, 0, sizeof ctl);
    uint16_t stage = 5;
    uint32_t size = sizeof code;
    memcpy(ctl + 0x56, &stage, 2), memcpy(ctl + 0x44, &size, 4);   // compute; code size (nvn2_program_length)
    CHECK(tx_prepare(ctl, code), "texel copy: the prepared shader could not be written to %s", tx_dir);
    static prog_t prog;
    memset(&prog, 0, sizeof prog);
    prog.magic = NVN_PROG_MAGIC, prog.nstage = 1, prog.serial = 0x7770;
    prog.sd[0].data = (uint64_t)(uintptr_t)code, prog.sd[0].control = ctl;

    pool_t cpu = {.magic = NVN_POOL_MAGIC, .flags = 0x22, .mem = guest + 0xF00000, .size = 0x100000, .game_mem = guest + 0xF00000};
    CHECK(b->pool_init(&cpu), "pool_init of a CPU-visible pool for the texel copy part");
    uint64_t base = (uint64_t)(uintptr_t)cpu.mem;
    for (int i = 0; i < TX_N; i++) {
        uint32_t bv = 0xB0000000u + (uint32_t)i, cv = 0xC0000000u + (uint32_t)i;
        memcpy(cpu.mem + 4 * i, &bv, 4), memcpy(cpu.mem + 0x1000 + 4 * i, &cv, 4);
    }
    int bad = tx_run(b, "host pool", &cpu, base + 0x2000 + uoff, base, base + 0x1000, base + 0x3000, &prog, 1);
    if (!bad) {
        pool_t phys = {.magic = NVN_POOL_MAGIC, .flags = 0x189, .mem = (uint8_t *)(uintptr_t)RT_GPU_VA_BASE,
                       .size = 0x100000, .game_mem = guest + 0xA00000};
        CHECK(b->pool_init(&phys), "pool_init of a physical pool for the texel copy part");
        bad = tx_run(b, "physical pool", &phys, (uint64_t)(uintptr_t)phys.mem + 0x2000 + uoff, base, base + 0x1000,
                     base + 0x3000, &prog, 0);
        b->finish();
        b->pool_fini(&phys);
    }
    b->finish();
    b->pool_fini(&cpu);
    return bad;
}

int probe_vkexec(void) {
    main_tid = plat_thread_id();
    // The texel copy part's program is prepared into a folder of its own: set before any shader lookup reads the setting
    // (gfx_shader.c prepared_paths, once); a missing program is not dumped or queued for translation
    if (!plat_temp_dir(tx_dir, sizeof tx_dir - 32)) snprintf(tx_dir, sizeof tx_dir, ".");
    snprintf(tx_dir + strlen(tx_dir), sizeof tx_dir - strlen(tx_dir), "/orbitals-probe-spirv");
    plat_setenv("ORBITALS_SPIRV", tx_dir);
    plat_setenv("ORBITALS_SPIRV_DUMP", "0");
    // The exact colour checks need the plain picture, whatever orbitals.ini says: the SDR swapchain (HDR10, ORBITALS_HDR auto on an
    // HDR screen, encodes them in PQ) and no performance overlay (it draws over the top right corner)
    plat_setenv("ORBITALS_HDR", "off");
    plat_setenv("ORBITALS_PERF_OVERLAY", "off");
    const GfxBackend *b = &gfx_vulkan_backend;
    uint64_t heap = 0;
    CHECK(mem_set_heap_size(16ull << 20, &heap) == 0 && heap, "SetHeapSize 16 MiB");
    uint8_t *guest = (uint8_t *)(uintptr_t)heap;
    uint64_t first = 0, last = 0;
    int w = 0, h = 0, inside = 0, xfer_bytes = 0;
    int bad = test_c0();   // CPU only: before the device checks
    if (!bad) bad = test_recent();
    if (!bad) bad = test_sync(b, guest, &first, &last) || test_present(b, guest, &w, &h);
    int sync_bad = bad;
    if (!bad) bad = test_clear(b, guest, &inside);
    if (!bad) bad = test_xfer(b, guest, &xfer_bytes);
    int pitch_bytes = 0;
    if (!bad) bad = test_pitch(b, guest, &pitch_bytes);
    if (!bad) bad = test_copy_mips(b, guest);
    int zero_bytes = 0;
    if (!bad) bad = test_zero(b, guest, &zero_bytes);
    int nvnx_bytes = 0, mirror_bytes = 0;
    if (!bad) bad = test_nvnx(b, guest, &nvnx_bytes);
    if (!bad) bad = test_mirror(b, guest, &mirror_bytes);
    if (!bad) bad = test_rtstats(b, guest);
    int dbounds = 0;   // -1: skipped (no depthBounds feature)
    if (!bad) bad = (dbounds = test_depth_bounds()) > 0;
    int texel_copy = 0;   // -1: skipped (no offset is off the alignment)
    if (!bad) bad = (texel_copy = test_texel_gpu_copy(b, guest)) > 0;
    b->finish();
    vk_pipeline_shutdown();   // the pipelines and the replay's stand-ins go before the device
    vk_exec_draw_shutdown();
    vk_exec_xfer_shutdown();
    vk_backend_shutdown();
    long errors = vk_validation_errors_total();
    if (bad || errors) {
        printf("probe-vkexec: FAILED (%s, %ld validation errors)\n",
               sync_bad ? "a sync check failed" : bad ? "a clear or xfer check failed" : "checks passed", errors);
        return 1;
    }
    printf("probe-vkexec: sync part passed (%d submissions, fences %llu..%llu, %d completion callbacks in submit order "
           "on the completion thread, guest word visible after fence_wait, finish drained, present %dx%d exact, "
           "0 validation errors)\n",
           SUBMITS + TAIL + 1, (unsigned long long)first, (unsigned long long)last, SUBMITS + TAIL, w, h);
    printf("probe-vkexec: clear part passed (RGBA8 + D32 %dx%d: image clears outside a pass, scissored attachment "
           "clears in a pass on %d texels, read back exact, 0 validation errors)\n",
           TEX_W, TEX_H, inside);
    printf("probe-vkexec: xfer part passed (B2B between CPU-visible pools, B2T + T2B round trip and T2T of a %dx%d RGBA8 "
           "texture exact, CLEAR_TEX exact, event WRITE + ADD, timestamp and samples-passed reports in guest memory after "
           "fence_wait, %d bytes compared, 0 validation errors)\n",
           XF_W, XF_H, xfer_bytes);
    printf("probe-vkexec: pitch part passed (a %dx%d RGBA16F LINEAR_RENDER_TARGET texture filled by a buffer copy holds the "
           "texels in its pool bytes after the fence wait, %d bytes compared)\n", PT_W, PT_H, pitch_bytes);
    printf("probe-vkexec: nvnx part passed (ClearBuffer then ReportValue in GPU order, a CPU-invisible pool fill copied out, "
           "Downsample 64x64 -> 32x32 within 1 of the 2x2 average, stencil view aspect of D24S8, %d bytes compared)\n",
           nvnx_bytes);
    printf("probe-vkexec: c0 and zero parts passed (c0 tables, dispatch size, point size and base instance at their offsets, "
           "unbound slots zero; %d bytes of an unwritten physical-pool texture read zero, ORBITALS_FIX_ZERO=%s)\n",
           zero_bytes, cfg_value("ORBITALS_FIX_ZERO"));
    printf("probe-vkexec: rtstats part passed (ORBITALS_RTSTATS: a NaN rectangle in a %dx%d RGBA16F target hit the nan rule "
           "only, the same target all grey the constant rule only, no inf)\n", TEX_W, TEX_H);
    printf("probe-vkexec: target history part passed (a target rendered the frame before and a layer rendered 12 frames "
           "before are recent; one last rendered 60 frames before and one never rendered are not)\n");
    if (dbounds < 0)
        printf("probe-vkexec: depth bounds part: OP_DEPTH_BOUNDS reaches the draw state, clamped to [0, 1]; GPU part "
               "skipped (this GPU has no depthBounds feature: the test is not applied)\n");
    else
        printf("probe-vkexec: depth bounds part passed (OP_DEPTH_BOUNDS reaches the draw state, clamped to [0, 1]; a %dx%d "
               "D32 attachment storing 0.25 | 0.75: bounds [0.2, 0.3] kept the 0.25 half only, the test off kept both, "
               "stored depth unchanged; through the recorder thread, in two command buffers)\n", DB_W, DB_H);
    if (texel_copy < 0)
        printf("probe-vkexec: texel copy part skipped (minTexelBufferOffsetAlignment 1: every offset is aligned)\n");
    else
        printf("probe-vkexec: texel copy part passed (%d R32UI texels of a uniform texel buffer %llu bytes off "
               "minTexelBufferOffsetAlignment %llu, read by a compute dispatch: the GPU's B over the CPU's A, B again, then "
               "C written between two reads of the same handle; the same on a physical pool)\n", TX_N,
               (unsigned long long)(tx_align / 2), (unsigned long long)tx_align);
    if (vk_mirror_on)
        printf("probe-vkexec: mirror part passed (B2B and fill in a VRAM mirror written back by the fence, a CPU write "
               "between submissions mirrored, CPU bytes beside a fill kept, %d bytes compared)\n", mirror_bytes);
    else
        printf("probe-vkexec: mirror part skipped (memory mode import)\n");
    return 0;
}

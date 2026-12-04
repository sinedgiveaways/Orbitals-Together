#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfg.h"
#include "gfx.h"
#include "host.h"
#include "nvn_api.h"
#include "nvn_hmap.h"
#include "nvn_tex.h"
#include "tex.h"
#include "vk.h"
#include "vk_exec.h"
#include "vk_tex_internal.h"
#include "platform/platform.h"

// ---------------------------------------------------------------- texel reads and writes

int region_of(const tex_t *t, const view_t *v, const NVNcopyRegion *r, uint64_t row, uint64_t img, Region *g) {
    g->bpb = nvn_fmt_bpb(t->d.format, &g->bw, &g->bh);
    if (!g->bpb || r->width <= 0 || r->height <= 0 || r->depth < 0 || r->xoffset < 0 || r->yoffset < 0 || r->zoffset < 0 ||
        r->xoffset % g->bw || r->yoffset % g->bh)
        return 0;
    g->level = v && v->set_levels ? v->base_level : 0;
    g->layer0 = v && v->set_layers ? v->min_layer : 0;
    g->nz = r->depth ? r->depth : 1;
    g->is3d = t->d.target == NVN_TEXTURE_TARGET_3D;
    g->wb = (size_t)((r->width + g->bw - 1) / g->bw) * (size_t)g->bpb;
    g->hb = (size_t)(r->height + g->bh - 1) / (size_t)g->bh;
    g->row = row ? row : g->wb;
    g->img = img ? img : g->row * g->hb;
    g->x0 = (size_t)(r->xoffset / g->bw) * (size_t)g->bpb;
    g->y0 = (size_t)(r->yoffset / g->bh);
    return 1;
}

// Pool bytes <-> caller rows of the region alone (nvn_texels_box). MacNativeGames' nvn_mtl.m goes through a
// linear copy of the whole level; for a small region of a large texture that cost tens of milliseconds while the guest
// thread held its virtual core and the caller the texture lock (monsters2 replay, frames 765-790).
int storage_texels(const tex_t *t, const Region *g, const NVNcopyRegion *r, uint8_t *mem, int write) {
    for (int z = 0; z < g->nz; z++) {
        unsigned layer = g->is3d ? 0 : g->layer0 + (unsigned)r->zoffset + (unsigned)z;
        uint32_t slice = g->is3d ? (uint32_t)(r->zoffset + z) : 0;
        if (nvn_texels_box(&t->d, g->level, layer, (uint32_t)g->x0, (uint32_t)g->y0, slice, (uint32_t)g->wb,
                           (uint32_t)g->hb, t->mem, mem + (size_t)z * g->img, g->row, !write))
            return 0;
    }
    return 1;
}

static int read_aspect(const Tex *e, VkImageAspectFlags *a) {
    if (!e->f.depth && !e->f.stencil) { *a = VK_IMAGE_ASPECT_COLOR_BIT; return 1; }
    switch (e->t.d.format) {   // packed depth-stencil storage has no single-aspect copy
    case 0x31: *a = VK_IMAGE_ASPECT_STENCIL_BIT; return 1;
    case 0x32: case 0x34: *a = VK_IMAGE_ASPECT_DEPTH_BIT; return 1;
    default: return 0;
    }
}

// Image <-> caller rows through a staging buffer; the GPU copy is waited for.
int image_texels(Tex *e, const Region *g, const NVNcopyRegion *r, uint8_t *mem, int write) {
    static volatile int32_t n_astc, n_ds;
    VkCtx *c = vk_ctx();
    VkImageAspectFlags aspect;
    if (e->f.astc_bw && !write) {
        log_limited(&n_astc, "ReadTexels of ASTC texture %#llx: the image holds decoded RGBA8; zeros returned",
                    (unsigned long long)e->pub.addr);
        return 0;
    }
    if (!read_aspect(e, &aspect)) {
        log_limited(&n_ds, "texels of packed depth-stencil format %#x are not copied", e->t.d.format);
        return 0;
    }
    Region gd;   // vk_tex_image.c tex_drop: image level = NVN level - drop
    if (e->pub.drop) {
        if (g->level < e->pub.drop) return write;   // a write to a level the image leaves out: done; a read: nothing
        gd = *g, gd.level -= e->pub.drop, g = &gd;
    }
    if (g->level >= e->pub.levels) return 0;
    uint32_t w = (uint32_t)r->width, h = (uint32_t)r->height;
    int rgb = e->f.expand_rgb, astc = e->f.astc_bw != 0, agpu = astc && write && vk_astc_gpu();
    // The staging rows hold whole blocks (g->wb bytes, g->hb rows of blocks); Vulkan wants the extent in whole blocks
    // too, or reaching the level's edge (VUID 00207/00208): MKW writes 1019x1023 texels of BC7 into a 1024x1024 level.
    if (!astc && (g->bw > 1 || g->bh > 1)) {
        uint32_t lw = e->pub.width >> g->level, lh = e->pub.height >> g->level;
        uint32_t rw = (uint32_t)(g->wb / (size_t)g->bpb) * (uint32_t)g->bw, rh = (uint32_t)g->hb * (uint32_t)g->bh;
        lw = lw ? lw : 1, lh = lh ? lh : 1;
        w = rw < lw - (uint32_t)r->xoffset ? rw : lw - (uint32_t)r->xoffset;
        h = rh < lh - (uint32_t)r->yoffset ? rh : lh - (uint32_t)r->yoffset;
    }
    size_t texels = (size_t)w * h, ib = agpu ? 0 : astc ? 4 : rgb ? (size_t)g->bpb / 3 * 4 : 0;
    size_t slice = ib ? texels * ib : g->wb * g->hb;   // agpu: the raw blocks, decoded by vk_astc_record
    // A write goes into the open upload batch, its staging freed with it, and leaves without waiting: the next
    // submission's part follows the batch in queue order. Waiting for each write (vk_upload_flush(1)) cost ~2.3 ms
    // apiece: 19 of the 22 s mkw --replay took to load the title capture's 8 155 GPU-only textures. A read waits.
    VkBuffer sb;
    VmaAllocation sa = NULL;
    if (write) vk_upload_flush_over(64ull << 20);
    uint8_t *stg;
    VkCommandBuffer cb = VK_NULL_HANDLE;
    if (write) cb = vk_upload_begin_staging(slice * (size_t)g->nz, &sb, (void **)&stg);
    else stg = vk_staging(slice * (size_t)g->nz, &sb, &sa);
    VkBufferImageCopy *rg = calloc((size_t)g->nz, sizeof *rg);
    for (int z = 0; z < g->nz; z++) {
        uint8_t *s = stg + slice * (size_t)z;
        const uint8_t *m = mem + (size_t)z * g->img;
        if (write) {
            if (agpu) {
                for (size_t y = 0; y < g->hb; y++) memcpy(s + y * g->wb, m + y * g->row, g->wb);
            } else if (astc) {
                uint8_t *tight = malloc(g->wb * g->hb);
                for (size_t y = 0; y < g->hb; y++) memcpy(tight + y * g->wb, m + y * g->row, g->wb);
                uint64_t a0 = perf_begin();
                astc_decode_ldr_mt(tight, w, h, e->f.astc_bw, e->f.astc_bh, e->f.astc_srgb, s);
                perf_end(PERF_ASTC, a0);
                free(tight);
            } else if (rgb) {
                for (size_t y = 0; y < g->hb; y++) expand_rgb(e->t.d.format, m + y * g->row, s + y * w * ib, w);
            } else {
                for (size_t y = 0; y < g->hb; y++) memcpy(s + y * g->wb, m + y * g->row, g->wb);
            }
        }
        rg[z] = (VkBufferImageCopy){.bufferOffset = slice * (size_t)z,
                                    .imageSubresource = {aspect, g->level, g->is3d ? 0 : g->layer0 + (uint32_t)r->zoffset + (uint32_t)z, 1},
                                    .imageOffset = {r->xoffset, r->yoffset, g->is3d ? r->zoffset + z : 0},
                                    .imageExtent = {w, h, 1}};
    }
    if (!write) cb = vk_upload_begin();
    if (write) {
        barrier(cb, ALL_RW, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        int done = 0;
        if (agpu) {
            VkAstcRegion *ar = calloc((size_t)g->nz, sizeof *ar);
            for (int z = 0; z < g->nz; z++)
                ar[z] = (VkAstcRegion){.src = slice * (size_t)z, .w = w, .h = h, .slices = 1, .level = rg[z].imageSubresource.mipLevel,
                                       .layer = rg[z].imageSubresource.baseArrayLayer, .offset = rg[z].imageOffset,
                                       .lw = e->pub.width >> g->level, .lh = e->pub.height >> g->level};
            uint64_t a0 = perf_begin();
            done = vk_astc_record(cb, sb, slice * (size_t)g->nz, ar, g->nz, e->f.astc_bw, e->f.astc_bh, e->f.astc_srgb,
                                  e->pub.image, aspect, e->f.astc_bc7, VK_NULL_HANDLE);
            perf_end(PERF_ASTC, a0);
            free(ar);
        }
        if (!agpu) vkCmdCopyBufferToImage(cb, sb, e->pub.image, VK_IMAGE_LAYOUT_GENERAL, (uint32_t)g->nz, rg);
        else if (!done) log_limited(&n_astc, "WriteTexels of ASTC texture %#llx not decoded on the GPU: left as it was",
                                    (unsigned long long)e->pub.addr);
        barrier(cb, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, ALL_RW);
    } else {
        barrier(cb, ALL_RW, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        vkCmdCopyImageToBuffer(cb, e->pub.image, VK_IMAGE_LAYOUT_GENERAL, sb, (uint32_t)g->nz, rg);
        barrier(cb, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT,
                VK_ACCESS_2_HOST_READ_BIT);
    }
    vk_upload_end();
    if (!write) {
        vk_upload_flush(1);
        vmaInvalidateAllocation(c->vma, sa, 0, VK_WHOLE_SIZE);
        for (int z = 0; z < g->nz; z++) {
            const uint8_t *s = stg + slice * (size_t)z;
            uint8_t *m = mem + (size_t)z * g->img;
            for (size_t y = 0; y < g->hb; y++) {
                if (rgb) shrink_rgb(e->t.d.format, s + y * w * ib, m + y * g->row, w);
                else memcpy(m + y * g->row, s + y * g->wb, g->wb);
            }
        }
    }
    free(rg);
    if (sa) vmaDestroyBuffer(c->vma, sb, sa);
    return 1;
}

static void zero_rows(const Region *g, uint8_t *dst) {
    for (int z = 0; z < g->nz; z++)
        for (size_t y = 0; y < g->hb; y++) memset(dst + (size_t)z * g->img + y * g->row, 0, g->wb);
}

int vk_texture_read_image(const tex_t *t, const view_t *v, const NVNcopyRegion *r, uint8_t *dst, uint64_t row, uint64_t img) {
    Region g;
    if (!t || !region_of(t, v, r, row, img, &g)) return 0;
    lock();
    Tex *e = entry_of(t);
    int ok = 0;
    if (e) {
        make_fresh(e);
        ok = image_texels(e, &g, r, dst, 0);
    }
    unlock();
    if (!ok) zero_rows(&g, dst);
    return ok;
}

// ReadTexels: the pool bytes are the content of a mirrored texture the GPU has not rendered into; every other texture
// is read back from its image.
void vk_read_texels(const tex_t *t, const view_t *v, const NVNcopyRegion *r, uint8_t *dst, uint64_t row, uint64_t img) {
    static volatile int32_t n_bad;
    Region g;
    if (!region_of(t, v, r, row, img, &g)) {
        log_limited(&n_bad, "ReadTexels: invalid region %d,%d,%d %dx%dx%d (format %#x)", r->xoffset, r->yoffset,
                    r->zoffset, r->width, r->height, r->depth, t->d.format);
        return;
    }
    lock();
    Tex *e = entry_of(t);
    int ok = 0;
    if (e && e->pub.mirrored && !e->pub.gpu_owned) ok = storage_texels(t, &g, r, dst, 0);
    else if (e) {
        make_fresh(e);
        ok = image_texels(e, &g, r, dst, 0);
    }
    unlock();
    if (!ok) zero_rows(&g, dst);
}

// WriteTexels: a mirrored texture gets the texels in its pool bytes (and in its image once the GPU owns it); every
// other texture in its image.
void vk_write_texels(const tex_t *t, const view_t *v, const NVNcopyRegion *r, const uint8_t *src, uint64_t row, uint64_t img) {
    static volatile int32_t n_bad;
    Region g;
    if (!region_of(t, v, r, row, img, &g) || (v && v->set_format && v->format != t->d.format)) {
        log_limited(&n_bad, "WriteTexels: invalid region %d,%d,%d %dx%dx%d or view format (format %#x)", r->xoffset,
                    r->yoffset, r->zoffset, r->width, r->height, r->depth, t->d.format);
        return;
    }
    lock();
    Tex *e = entry_of(t);
    if (tracing((uintptr_t)t->mem))
        rt_log("vk: trace %#llx: WriteTexels %d,%d %dx%d into entry %p (mirrored %d, uploaded %d, gpu-owned %d)",
               (unsigned long long)(uintptr_t)t->mem, r->xoffset, r->yoffset, r->width, r->height, (void *)e,
               e ? e->pub.mirrored : -1, e ? e->uploaded : -1, e ? e->pub.gpu_owned : -1);
    if (e && e->pub.mirrored) {
        if (!storage_texels(t, &g, r, (uint8_t *)src, 1))
            log_limited(&n_bad, "WriteTexels: region outside level %u of texture %#llx", g.level, (unsigned long long)e->pub.addr);
        vk_guest_written((uintptr_t)t->mem, t->L.size);
        if (e->pub.gpu_owned) {
            if (image_texels(e, &g, r, (uint8_t *)src, 1) && g.level < 16) e->lv_seq[g.level] = 0;
        }
        else if (e->uploaded) e->wt_n++;
    } else if (e) {
        image_texels(e, &g, r, (uint8_t *)src, 1);
    }
    unlock();
}

// ---------------------------------------------------------------- CPU reads of GPU-written storage
// A mirrored texture the GPU rendered into holds its texels in its image only; its storage keeps what the CPU last put
// there. The game may still read that storage with the CPU: TotK moves its generated grass maps between pools with
// memcpy once the GPU is done, and the copy then carried zeros. Such a read writes the image back first.
// Compare the level's bytes when the GPU copy recorded a baseline. A write to a neighbouring level can stamp a
// shared page, and some levels have no page to themselves. The byte comparison handles both cases.
static int level_cpu_written(const Tex *e, unsigned nl) {
    if (e->lv_hash[nl]) return level_hash(e, nl) != e->lv_hash[nl];
    const nvn_texdesc *d = &e->t.d;
    unsigned total = e->pub.levels + e->pub.drop, layers = d->target == NVN_TEXTURE_TARGET_3D ? 1 : e->pub.layers;
    uint64_t lsz = layers > 1 && e->t.L.layer_size ? e->t.L.layer_size : e->t.L.size;
    uint64_t a = nvn_tex_level_offset(d, nl), b = nl + 1 < total ? nvn_tex_level_offset(d, nl + 1) : lsz;
    if (b <= a) return 1;   // no layout for it: as written, left alone
    for (unsigned ly = 0; ly < layers; ly++) {
        uint64_t pages;
        if (vk_mem_cpu_pages(e->pub.addr + ly * lsz + a, b - a, e->gpu_gen, &pages)) return 1;
    }
    return 0;
}

// ---- texture bytes put into guest memory by the host (write_back_levels, lwb_apply)
// Between vk_mem_host_wb_begin and its checked end the copies are stamped the GPU's, so that the VRAM mirror does not
// send the pages back and merge_cpu_writes does not take them for the CPU's. The copies write their ranges whole; the
// first and last page of a range may hold other data, and a CPU write to it meanwhile would be stamped the GPU's too and
// left out of the mirror (the torn bone matrices of the merged write-backs, vk_mem_mirror.c wm_cpu_changed). So those
// pages' bytes outside the ranges are kept from before the window and compared at its end.
// The ranges stay apart, however many (a texture array's layers can be thousands): a CPU write in a gap between two of
// them is the CPU's like one beside them. Before, past 64 ranges they became one interval over the gaps, and a CPU write
// there was taken for the copies'. Sorted at begin, overlapping ones joined (their union), so they are disjoint.
typedef struct { uint64_t lo, hi; } HwbRange;
typedef struct {
    HwbRange *r;
    int n, cap;
    uint64_t *lo, *hi;   // the ranges again, for vk_mem_host_wb_begin / _end_check
    uint64_t *page;      // the ranges' first and last pages, sorted, each once
    uint8_t *snap;       // their bytes before the window, 0x1000 each, in page order
    int np;
} HostWb;

static void hostwb_add(HostWb *w, uint64_t lo, uint64_t hi) {
    if (hi <= lo) return;
    if (w->n && w->r[w->n - 1].hi == lo) { w->r[w->n - 1].hi = hi; return; }   // contiguous: one range
    if (w->n == w->cap) {
        w->cap = w->cap ? w->cap * 2 : 16;
        HwbRange *nr = realloc(w->r, sizeof *nr * (size_t)w->cap);
        if (!nr) rt_fatal("vk: out of memory for a texture write-back");
        w->r = nr;
    }
    w->r[w->n++] = (HwbRange){lo, hi};
}

static int hwb_range_cmp(const void *x, const void *y) {
    const HwbRange *a = x, *b = y;
    return a->lo < b->lo ? -1 : a->lo > b->lo;
}

static int hwb_u64_cmp(const void *x, const void *y) {
    uint64_t a = *(const uint64_t *)x, b = *(const uint64_t *)y;
    return a < b ? -1 : a > b;
}

static void hostwb_begin(HostWb *w) {
    w->np = 0, w->snap = NULL, w->lo = w->hi = w->page = NULL;
    if (!w->n) return;
    qsort(w->r, (size_t)w->n, sizeof *w->r, hwb_range_cmp);
    int u = 0;   // overlapping or touching ranges (level_span's whole-storage fallback) as their union: no gap is added
    for (int i = 0; i < w->n; i++)
        if (u && w->r[i].lo <= w->r[u - 1].hi) {
            if (w->r[i].hi > w->r[u - 1].hi) w->r[u - 1].hi = w->r[i].hi;
        } else {
            w->r[u++] = w->r[i];
        }
    w->n = u;
    w->lo = malloc(sizeof *w->lo * (size_t)w->n), w->hi = malloc(sizeof *w->hi * (size_t)w->n);
    w->page = malloc(sizeof *w->page * 2 * (size_t)w->n);
    if (!w->lo || !w->hi || !w->page) rt_fatal("vk: out of memory for a texture write-back");
    for (int i = 0; i < w->n; i++) {
        w->lo[i] = w->r[i].lo, w->hi[i] = w->r[i].hi;
        w->page[w->np++] = w->r[i].lo & ~0xfffull;
        w->page[w->np++] = (w->r[i].hi - 1) & ~0xfffull;
    }
    qsort(w->page, (size_t)w->np, sizeof *w->page, hwb_u64_cmp);
    int k = 0;
    for (int j = 0; j < w->np; j++)
        if (!k || w->page[k - 1] != w->page[j]) w->page[k++] = w->page[j];
    w->np = k;
    w->snap = malloc((size_t)w->np * 0x1000);
    if (!w->snap) rt_fatal("vk: out of memory for a texture write-back");
    for (int j = 0; j < w->np; j++) mem_copy_out(w->snap + (size_t)j * 0x1000, w->page[j], 0x1000);   // before begin
    vk_mem_host_wb_begin(w->lo, w->hi, w->n);
}

// A page of the ranges written during the window: one wholly inside a range holds the copies' bytes; on a first or last
// page, a byte that no range covers and that moved since the snapshot is a CPU write.
static int hostwb_cpu_changed(uint64_t page, void *arg) {
    HostWb *w = arg;
    const uint64_t *f = bsearch(&page, w->page, (size_t)w->np, sizeof *w->page, hwb_u64_cmp);
    if (!f) return 0;
    uint8_t g[0x1000], ours[0x1000];
    mem_copy_out(g, page, sizeof g);
    const uint8_t *s = w->snap + (size_t)(f - w->page) * 0x1000;
    if (!memcmp(g, s, sizeof g)) return 0;
    memset(ours, 0, sizeof ours);
    int lo = 0, hi = w->n;   // the first range ending past the page's start (disjoint and sorted: ends sorted too)
    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (w->r[m].hi <= page) lo = m + 1;
        else hi = m;
    }
    for (int i = lo; i < w->n && w->r[i].lo < page + 0x1000; i++) {
        uint64_t a = w->r[i].lo > page ? w->r[i].lo - page : 0;
        uint64_t b = w->r[i].hi < page + 0x1000 ? w->r[i].hi - page : 0x1000;
        memset(ours + a, 1, b - a);
    }
    for (int k = 0; k < 0x1000; k++)
        if (g[k] != s[k] && !ours[k]) return 1;
    return 0;
}

static void hostwb_end(HostWb *w) {
    if (w->n) vk_mem_host_wb_end_check(w->lo, w->hi, w->n, hostwb_cpu_changed, w);
    free(w->snap), free(w->lo), free(w->hi), free(w->page), free(w->r);
    *w = (HostWb){0};
}

// The bytes NVN level nl of layer ly takes in e's storage, as guest addresses (the whole storage when unknown)
static void level_span(const Tex *e, unsigned nl, unsigned ly, uint64_t *lo, uint64_t *hi) {
    const nvn_texdesc *d = &e->t.d;
    unsigned total = e->pub.levels + e->pub.drop, layers = d->target == NVN_TEXTURE_TARGET_3D ? 1 : e->pub.layers;
    uint64_t lsz = layers > 1 && e->t.L.layer_size ? e->t.L.layer_size : e->t.L.size;
    uint64_t a = nvn_tex_is_linear(d) ? 0 : nvn_tex_level_offset(d, nl);
    uint64_t b = nvn_tex_is_linear(d) || nl + 1 >= total ? lsz : nvn_tex_level_offset(d, nl + 1);
    if (b <= a || (uint64_t)ly * lsz + b > e->t.L.size) {
        *lo = e->pub.addr, *hi = e->pub.addr + e->t.L.size;
        return;
    }
    *lo = e->pub.addr + ly * lsz + a, *hi = e->pub.addr + ly * lsz + b;
}

// For copy-written mip chains, `levels_to_write` selects the levels the CPU left alone. All ones keeps the original
// write-back for textures without per-level ownership.
// Unreal streams a mip in that way: the CPU writes the new top level, then reads the levels below it, which the GPU
// copied from the old texture and which only the image held; skipping the whole texture as soon as one page was the
// CPU's handed that read the bytes the memory had before the copy (the asteroids' base colours in another texture's
// blocks, dump-asteroid9/10, 03/12/2026). The levels that went back hash as the storage now (level_hash), so that
// merge_cpu_writes does not take the same bytes in again when the game writes them back.
static void write_back_levels(Tex *e, uint32_t levels_to_write) {
    const nvn_texdesc *d = &e->t.d;
    int linear = nvn_tex_is_linear(d), is3d = d->target == NVN_TEXTURE_TARGET_3D;
    int per_level = levels_to_write != ~0u;
    uint32_t levels = linear ? 1 : e->pub.levels, layers = linear || is3d ? 1 : e->pub.layers;
    uint32_t back = 0;   // NVN levels written back (per_level)
    // The memcpy below is GPU bytes, not the CPU's: the write watch would count it as the CPU's, and the VRAM mirror's
    // next sync would send these pages back, the bytes of other data sharing their first and last pages included, over
    // what the GPU wrote there since (vk_mem_host_wb_begin, pmocer fd6c046: Niagara buffers torn the same way)
    // the ranges are the levels written back (HostWb: other data on their edge pages keeps its CPU writes)
    HostWb w = {.n = 0};
    for (uint32_t lv = 0; lv < levels; lv++) {
        uint32_t nl = lv + e->pub.drop;
        if (!linear && levels > 1 && nl < 32 && !(e->gpu_lv >> nl & 1)) continue;
        if (per_level && !(levels_to_write >> nl & 1)) continue;
        for (uint32_t ly = 0; ly < layers; ly++) {
            uint64_t a, b;
            level_span(e, nl, ly, &a, &b);
            hostwb_add(&w, a, b);
        }
    }
    hostwb_begin(&w);
    for (uint32_t lv = 0; lv < levels; lv++) {
        uint32_t nl = lv + e->pub.drop;   // the NVN level of image level lv
        // a level the GPU never wrote is the storage's (merge_cpu_writes): the image may not have its newest bytes
        if (!linear && levels > 1 && nl < 32 && !(e->gpu_lv >> nl & 1)) continue;
        if (per_level && !(levels_to_write >> nl & 1)) continue;
        int copied = 1;
        for (uint32_t ly = 0; ly < layers; ly++) {
            view_t v = {.set_levels = 1, .set_layers = 1, .base_level = (uint8_t)nl, .min_layer = (uint16_t)ly};
            NVNcopyRegion r = {.width = (int)mip(d->width, nl),
                               .height = d->target == 0 || d->target == 3 ? 1 : (int)mip(d->height, nl),
                               .depth = is3d ? (int)mip(d->depth, nl) : 1};
            Region g;
            if (!region_of(&e->t, &v, &r, 0, 0, &g)) { copied = 0; continue; }
            uint8_t *buf = malloc(g.img * (size_t)g.nz);
            if (!buf) rt_fatal("vk: out of memory for a texture write-back");
            if (!image_texels(e, &g, &r, buf, 0) || !storage_texels(&e->t, &g, &r, buf, 1)) copied = 0;
            free(buf);
        }
        if (per_level && copied) back |= 1u << nl;
    }
    hostwb_end(&w);
    e->gpu_dirty = 0;
    if (per_level) {
        // gpu_gen stays: the levels the CPU rewrote are still newer than the image for merge_cpu_writes
        e->lv_published |= back;
        for (unsigned nl = 0; nl < 16; nl++) {
            if (!(back >> nl & 1)) continue;
            e->lv_hash[nl] = level_hash(e, nl);
            e->lv_seq[nl] = 0;
        }
        return;
    }
    // the write-back is a write to the storage too: gpu_gen past it, so that stale_note sees only the game's writes
    // (gpu_gen is read only while gpu_dirty is set, which a new GPU write sets with a new gpu_gen)
    storage_rewritten(e, 0, &e->gpu_gen);
}

static uint32_t write_back_mask(const Tex *e) {
    unsigned end = e->pub.levels + e->pub.drop;
    if (!nvn_tex_is_linear(&e->t.d) && e->pub.levels > 1 && e->gpu_lv != ~0u && end <= 16) {
        uint32_t levels = 0;
        uint32_t missing = e->gpu_lv & ~e->lv_published;
        for (unsigned lv = e->pub.drop; lv < end; lv++)
            if ((missing >> lv & 1) && !level_cpu_written(e, lv)) levels |= 1u << lv;
        return levels;
    }
    uint32_t now;
    return storage_rewritten(e, e->gpu_gen, &now) == 1 ? 0 : ~0u;
}

// Mirrored textures overlapping [addr, addr+size) that the GPU wrote since their last write-back.
static int owned_dirty(uint64_t addr, uint64_t size, Tex **hit) {
    int n = 0;
    for (int i = owned_lower(addr > max_owned ? addr - max_owned : 0); i < nowned && owned[i]->pub.addr < addr + size; i++) {
        Tex *e = owned[i];
        if (__atomic_load_n(&e->gpu_dirty, __ATOMIC_RELAXED) && e->pub.addr + e->t.L.size > addr) {
            if (!hit) return 1;
            hit[n++] = e;
        }
    }
    return n;
}

// A storage image may be written by the shaders of the submission being recorded (texture lock held, vk_exec_bind.c
// tex_info). Its storage is not marked GPU-owned: only the write fence for ReadTexels.
void vk_texture_storage_bound_locked(const VkTexImage *img, int written) {
    Tex *e = (Tex *)img;   // pub is the first member
    if (written) {
        // GfxShaderRes.flags bit 2 (value 4) is set only for an image the shader may store into.
        // Reuse the full GPU-write path: ownership, dirty generation, write-back fence and alias ordering.
        // The texture lock is recursive and is already held by descriptor construction.
        vk_texture_gpu_written(&e->t);
        return;
    }
    alias_wrote(e);        // a read-only storage image still participates in alias ordering
    uint64_t f = vk_exec_recording_fence();
    if (f > e->wr_fence) e->wr_fence = f;
}

uint64_t vk_texture_last_write(const tex_t *t) {
    lock();
    Tex *e = entry_of(t);
    uint64_t f = e ? e->wr_fence : 0;
    unlock();
    return f;
}

size_t vk_texture_texel_span(const tex_t *t, const view_t *v, const NVNcopyRegion *r, uint64_t row, uint64_t img) {
    Region g;
    if (!region_of(t, v, r, row, img, &g)) return 0;
    return (size_t)(g.nz - 1) * g.img + (g.hb - 1) * g.row + g.wb;
}

int vk_texture_cpu_stale(uint64_t addr, uint64_t size) {
    if (!size || !__atomic_load_n(&nowned, __ATOMIC_ACQUIRE)) return 0;
    plat_mutex_lock_shared(&owned_lock);
    int dirty = owned_dirty(addr, size, NULL);
    plat_mutex_unlock_shared(&owned_lock);
    return dirty;
}

// The newest submission recorded to write a GPU-written mirrored texture overlapping [addr, addr+size); 0: none.
uint64_t vk_texture_dirty_fence(uint64_t addr, uint64_t size) {
    if (!size || !__atomic_load_n(&nowned, __ATOMIC_ACQUIRE)) return 0;
    lock();
    uint64_t f = 0;
    for (int i = owned_lower(addr > max_owned ? addr - max_owned : 0); i < nowned && owned[i]->pub.addr < addr + size; i++) {
        const Tex *e = owned[i];
        if (!e->gpu_dirty || e->pub.addr + e->t.L.size <= addr) continue;
        if (e->gpu_fence > f) f = e->gpu_fence;
        if (e->wr_fence > f) f = e->wr_fence;
    }
    unlock();
    return f;
}

// The image is the newest content only while nothing wrote the storage since the GPU render: TotK finalizes grass maps,
// reuses their storage for new data and memcpys that data on, and writing the old image back first handed the copy
// a stale map or stale resource bytes (wrong textures in the distance). Every hit is checked before any is written
// back, since a write-back is itself a CPU write to storage another hit may share; the hits then go back oldest render
// first, so where two descriptors share storage the newer render wins.
static int write_back_hits(Tex **hit, int n) {
    if (!n) return 0;
    int k = 0;
    uint32_t *masks = malloc(sizeof *masks * (size_t)n);
    if (!masks) rt_fatal("vk: out of memory for a texture write-back");
    for (int i = 0; i < n; i++) {
        uint32_t mask = write_back_mask(hit[i]);
        if (!mask) hit[i]->gpu_dirty = 0;
        else masks[k] = mask, hit[k++] = hit[i];
    }
    for (int i = 1; i < k; i++)
        for (int j = i; j > 0 && hit[j - 1]->gpu_seq > hit[j]->gpu_seq; j--) {
            Tex *x = hit[j];
            uint32_t mask = masks[j];
            hit[j] = hit[j - 1], hit[j - 1] = x;
            masks[j] = masks[j - 1], masks[j - 1] = mask;
        }
    for (int i = 0; i < k; i++) write_back_levels(hit[i], masks[i]);
    for (int i = 0; i < k; i++) perf_count(PERF_CNT_WB);
    for (int i = k; i < n; i++) perf_count(PERF_CNT_WB_SKIP);
    free(masks);
    return k;
}

void vk_texture_write_back(uint64_t addr, uint64_t size) {
    lock();
    Tex **hit = malloc(sizeof *hit * (size_t)(nowned + 1));
    if (!hit) rt_fatal("vk: out of memory for a texture write-back");
    write_back_hits(hit, owned_dirty(addr, size, hit));   // owned[] cannot change while tex_lock is held
    free(hit);
    unlock();
}

// TotK's grass system renders a 128x128 RGBA8 map of cut and trampled grass into a CPU-cached pool every frame and its
// CPU code reads the pool bytes without nvnMemoryPoolInvalidateMappedRange (cut reactions: blades, insects, the cut
// itself). On the Switch the bytes are there once the frame's fence has passed. So when the
// CPU waits for a fence, mirrored targets up to WB_SMALL bytes rendered by work up to that fence go back to their
// storage, unless the CPU rewrote it since. Larger targets still go back on an invalidate, memcpy or ReadTexels.
// Pitch textures go back at the fence whatever their size (wb_at_fence). MKW fills, on the GPU, three pitch RGBA16F
// textures for each animation of its instanced characters (scale, rotation, translation: 8x1218 texels, 0x80 bytes a
// row, 152 KiB each) and its CPU code reads the pool bytes with plain loads, every frame, for each bone (1.8.0:
// main+0x42bea0). Left on the GPU, the storage stayed as the heap had it: zeros gave the bones scale 0 and stale bytes
// gave huge matrices, the giant triangles over Shy Guy Bazaar (#72; free roam there, the same drive: 17 of 600 frames
// wrong, then 0).
int vk_texture_small_dirty(void) { return __atomic_load_n(&small_pending, __ATOMIC_ACQUIRE); }

void vk_texture_write_back_small(uint64_t fence) {
    lock();
    __atomic_store_n(&small_pending, 0, __ATOMIC_RELAXED);
    plat_mutex_lock_shared(&owned_lock);
    int n = 0, later = 0;
    for (int i = 0; i < nowned; i++) n += owned[i]->gpu_dirty && wb_at_fence(&owned[i]->t.d, owned[i]->t.L.size);
    Tex **hit = n ? malloc(sizeof *hit * (size_t)n) : NULL;
    if (n && !hit) rt_fatal("vk: out of memory for a texture write-back");
    n = 0;
    for (int i = 0; i < nowned; i++) {
        Tex *e = owned[i];
        if (!e->gpu_dirty || !wb_at_fence(&e->t.d, e->t.L.size)) continue;
        if (e->gpu_fence > fence) later = 1;
        else hit[n++] = e;
    }
    plat_mutex_unlock_shared(&owned_lock);
    if (later) __atomic_store_n(&small_pending, 1, __ATOMIC_RELEASE);
    int k = write_back_hits(hit, n);
    static volatile int32_t n_pitch;
    for (int i = 0; i < k; i++)
        if (hit[i]->t.L.size > WB_SMALL)
            log_limited(&n_pitch, "pitch texture %#llx %ux%u format %#x (%llu bytes) written back to its storage at fence %llu",
                        (unsigned long long)hit[i]->pub.addr, hit[i]->t.d.width, hit[i]->t.d.height, hit[i]->t.d.format,
                        (unsigned long long)hit[i]->t.L.size, (unsigned long long)fence);
    free(hit);
    unlock();
}


// ---------------------------------------------------------------- GPU copies reach the storage, as on the console
// On the console a GPU copy into a texture writes its memory; here it writes the Vulkan image only, and the storage of
// the level keeps what was there before. Whatever the game's CPU then does with that memory (Unreal's mip streaming
// rewrites a texture with the levels below the new top one read back from it, and may copy a texture's memory on)
// carried those old bytes, each path a different glitch: the asteroids' base colours in another texture's blocks
// (dump-asteroid9/10, 03/12/2026), the rest still seen after 2d828ee and 5846800 fixed two of the paths. So a copy into
// a mip chain (CopyTextureToTexture, CopyBufferToTexture) also copies the written level into a host buffer in the
// same command buffer, and once its fence is done a thread of its own ("vk level wb") puts the texels into the storage
// in the console's layout. Skipped when the level's newest GPU write is a later one (lv_seq: that one comes back itself) or
// when the level's storage changed since the copy. The level's hash is kept (lv_hash): the game writing the same bytes
// again is not merged in. The readback and swizzle cost the copied bytes once, off the game and replay threads
// (a 1024x1024 BC1 stream-in copies 40-170 KiB). Single-level textures use the CPU-read write-back.
#define LWB_MAX (16ull << 20)   // larger levels are left to the CPU-read write-back
typedef struct LevelWb {
    TexKey key;
    VkImage image;
    unsigned level;      // NVN level
    uint64_t seq;        // lv_seq[level] then
    uint64_t storage_hash;
    uint64_t fence;
    tex_t t;
    Region g;
    NVNcopyRegion r;
    VkBuffer buf;
    VmaAllocation alloc;
    uint8_t *map;
    struct LevelWb *next;
} LevelWb;

static volatile int64_t lwb_n, lwb_bytes, lwb_skip_cpu, lwb_skip_newer;

// The completion thread hands the jobs to a thread of their own: its callbacks run before it advances the done value
// (vk_sync.c completion_main), and a thread waiting on a fence under the texture lock would wait for ever on a
// callback that waits for that lock.
static PlatMutex lwb_lock = PLAT_MUTEX_INIT;
static PlatCond lwb_cv = PLAT_COND_INIT;
static PlatCond lwb_applied = PLAT_COND_INIT;
static LevelWb *lwb_head, *lwb_tail;
static uint64_t lwb_active;
static uint32_t lwb_pending;
static PlatOnce lwb_once = PLAT_ONCE_INIT;

static void lwb_apply(LevelWb *j);

static int lwb_due(uint64_t fence) {
    if (lwb_active && lwb_active <= fence) return 1;
    for (const LevelWb *j = lwb_head; j; j = j->next)
        if (j->fence <= fence) return 1;
    return 0;
}

void vk_texture_wait_level_writebacks(uint64_t fence) {
    // Completion queues the copy before publishing the finished fence. Do not wait on Vulkan again or hold
    // the texture lock here: the worker needs that lock, and the game can read the pool as soon as we return.
    if (!__atomic_load_n(&lwb_pending, __ATOMIC_ACQUIRE)) return;
    NVN_BLOCKING();
    plat_mutex_lock(&lwb_lock);
    while (lwb_due(fence)) plat_cond_wait(&lwb_applied, &lwb_lock);
    plat_mutex_unlock(&lwb_lock);
}

static void lwb_main(void *arg) {
    (void)arg;
    for (;;) {
        plat_mutex_lock(&lwb_lock);
        while (!lwb_head) plat_cond_wait(&lwb_cv, &lwb_lock);
        LevelWb *j = lwb_head;
        lwb_head = j->next;
        if (!lwb_head) lwb_tail = NULL;
        lwb_active = j->fence;
        plat_mutex_unlock(&lwb_lock);
        lwb_apply(j);
        plat_mutex_lock(&lwb_lock);
        lwb_active = 0;
        __atomic_sub_fetch(&lwb_pending, 1, __ATOMIC_RELEASE);
        plat_cond_broadcast(&lwb_applied);
        plat_mutex_unlock(&lwb_lock);
    }
}

static void lwb_start(void *arg) {
    (void)arg;
    if (!plat_thread_spawn(lwb_main, NULL, "vk level wb", 0)) rt_fatal("vk: cannot start the level write-back thread");
}

static void lwb_ready(void *arg) {   // completion thread: the fence is done
    LevelWb *j = arg;
    j->next = NULL;
    plat_mutex_lock(&lwb_lock);
    if (lwb_tail) lwb_tail->next = j;
    else lwb_head = j;
    lwb_tail = j;
    __atomic_add_fetch(&lwb_pending, 1, __ATOMIC_RELEASE);
    plat_cond_signal(&lwb_cv);
    plat_mutex_unlock(&lwb_lock);
}

static void lwb_apply(LevelWb *j) {
    lock();
    Tex *e = nvn_hm_get(&by_key, &j->key);
    int ok = e && e->pub.image == j->image && !e->released && e->t.mem == j->t.mem;
    if (ok && e->lv_seq[j->level] != j->seq) ok = 0, plat_inc64(&lwb_skip_newer);
    else if (ok && level_hash(e, j->level) != j->storage_hash) ok = 0, plat_inc64(&lwb_skip_cpu);
    int64_t n = 0;
    VmaAllocator vma = vk_ctx()->vma;
    // the level's ranges (each layer's), written as the GPU's, their edge pages checked (HostWb)
    HostWb w = {.n = 0};
    if (ok) {
        unsigned layers = e->t.d.target == NVN_TEXTURE_TARGET_3D ? 1 : e->pub.layers;
        for (unsigned ly = 0; ly < layers; ly++) {
            uint64_t a, b;
            level_span(e, j->level, ly, &a, &b);
            hostwb_add(&w, a, b);
        }
        hostwb_begin(&w);
    }
    int stored = ok && vmaInvalidateAllocation(vma, j->alloc, 0, VK_WHOLE_SIZE) == VK_SUCCESS &&
                 storage_texels(&e->t, &j->g, &j->r, j->map, 1);
    if (ok) hostwb_end(&w);
    if (stored) {
        e->lv_hash[j->level] = level_hash(e, j->level);
        e->lv_published |= 1u << j->level;
        if (!(e->gpu_lv & ~e->lv_published)) __atomic_store_n(&e->gpu_dirty, 0, __ATOMIC_RELAXED);
        plat_add64(&lwb_bytes, (int64_t)(j->g.img * (size_t)j->g.nz));
        n = plat_inc64(&lwb_n);
    }
    unlock();
    vmaDestroyBuffer(vma, j->buf, j->alloc);
    free(j);
    if (n && (n == 1 || n % 4000 == 0))   // one write-back thread: no two lines at once
        rt_log("vk: GPU-copied texture levels put into their storage: %lld (%.1f MiB); skipped %lld the CPU rewrote "
               "since, %lld a later GPU write replaced", (long long)n, (double)__atomic_load_n(&lwb_bytes, __ATOMIC_RELAXED) / 1048576.0,
               (long long)__atomic_load_n(&lwb_skip_cpu, __ATOMIC_RELAXED),
               (long long)__atomic_load_n(&lwb_skip_newer, __ATOMIC_RELAXED));
}

int vk_texture_level_writeback(VkCommandBuffer cb, uint64_t fence, const tex_t *t, uint32_t nl) {
    if (!cb || !t || !t->mem) return 0;
    lock();
    Tex *e = entry_of(t);
    const nvn_texdesc *d = e ? &e->t.d : NULL;
    if (!e || !e->pub.mirrored || !e->pub.image || e->released || e->pub.levels < 2 || nl >= 16 || nl < e->pub.drop ||
        nl >= (uint32_t)e->pub.levels + e->pub.drop || e->pub.samples > 1 || e->f.depth || e->f.stencil ||
        e->f.vk != e->f.ideal || e->f.expand_rgb || e->f.astc_bw || e->f.chan[0] || e->sparse ||
        !(e->pub.aspect & VK_IMAGE_ASPECT_COLOR_BIT) || !e->lv_seq[nl] || !e->lv_hash[nl]) {
        unlock();
        return 0;
    }
    int is3d = d->target == NVN_TEXTURE_TARGET_3D;
    uint32_t layers = is3d ? 1 : e->pub.layers;
    view_t v = {.set_levels = 1, .set_layers = 1, .base_level = (uint8_t)nl};
    NVNcopyRegion r = {.width = (int)mip(d->width, nl),
                       .height = d->target == 0 || d->target == 3 ? 1 : (int)mip(d->height, nl),
                       .depth = is3d ? (int)mip(d->depth, nl) : (int)layers};
    Region g;
    if (!region_of(&e->t, &v, &r, 0, 0, &g) || g.img * (size_t)g.nz > LWB_MAX) {
        unlock();
        return 0;
    }
    LevelWb *j = calloc(1, sizeof *j);
    if (!j) rt_fatal("vk: out of memory for a texture level write-back");
    VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = g.img * (size_t)g.nz,
                             .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO,
                                  .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT};
    VmaAllocationInfo info;
    VmaAllocator vma = vk_ctx()->vma;
    VkResult result = vmaCreateBuffer(vma, &bi, &ai, &j->buf, &j->alloc, &info);
    if (result != VK_SUCCESS || !info.pMappedData) {
        if (result == VK_SUCCESS) vmaDestroyBuffer(vma, j->buf, j->alloc);
        free(j);
        unlock();
        return 0;
    }
    j->key = e->key, j->image = e->pub.image, j->level = nl, j->seq = e->lv_seq[nl];
    j->storage_hash = e->lv_hash[nl], j->fence = fence;
    j->t = e->t, j->g = g, j->r = r, j->map = info.pMappedData;
    uint32_t il = nl - e->pub.drop;   // image level
    VkBufferImageCopy c = {
        .bufferRowLength = (uint32_t)(g.wb / (size_t)g.bpb) * (uint32_t)g.bw,
        .bufferImageHeight = (uint32_t)g.hb * (uint32_t)g.bh,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, il, 0, is3d ? 1 : layers},
        .imageExtent = {mip(e->pub.width, il), mip(e->pub.height, il), is3d ? mip(e->pub.depth, il) : 1}};
    unlock();
    barrier(cb, ALL_RW, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    vkCmdCopyImageToBuffer(cb, j->image, VK_IMAGE_LAYOUT_GENERAL, j->buf, 1, &c);
    barrier(cb, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT,
            VK_ACCESS_2_HOST_READ_BIT);
    plat_once(&lwb_once, lwb_start, NULL);
    vk_completion_add(fence, lwb_ready, j);
    return 1;
}

// Native Oodle (patch set native-oodle, ORBITALS_PATCH_NATIVE_OODLE, off by default): the two calls of
// OodleLZ_Decompress (main+0x6620370) in Unreal's IoStore block decoder (main+0x4823c, main+0x482b4,
// recomp/patches-v1.txt) come here instead of the lifted decoder. Why: on the owner's PC (RTX 4080, 0.6.11) the three
// loading workers spend about 330 ms each in the lifted Oodle during the 1.35 s load pause, and the loading thread
// waits about 520 ms for their blocks; ooz (third_party/ooz) is the same format in native code.
//
// Only the case checked offline goes to ooz: an independent Kraken block of at most 64 KiB decompressed whose header is
// exactly 8C 06 (Kraken, restart, no CRC: the call asks for a CRC check, the block has none), the whole decode
// (thread phase 3), no dictionary before the output and no callback. 229 533 blocks of the game decoded that way
// matched the 36 940 expected hashes, and 150 with this project's compile options on Windows (GCC -O3 gave wrong bytes
// while reporting success: keep the build flags). Everything else, and a block ooz does not decode to exactly the
// expected size, goes to the game's decoder with its 14 arguments untouched. ooz writes up to OOZ_SAFE_SPACE bytes
// past the output and reads past the input, so it works on private copies and only the expected size reaches the game.
//
// ORBITALS_OODLE_VERIFY=1 (turns the set on, patches.c): both decoders run, the game gets the original's output, and
// the first difference in size or bytes is logged and switches the native path off for the session. Counters of what
// went native and why the rest did not are logged at most once a second while blocks come.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "ooz.h"
#include "platform/platform.h"

#define OODLE_DECOMPRESS 0x7006620370ull   // main+0x6620370, OodleLZ_Decompress (main at its fixed base)
#ifndef NATIVE_MAX_RAW
#define NATIVE_MAX_RAW 0x10000u            // the size checked offline
#endif
#define NATIVE_MAX_COMP (NATIVE_MAX_RAW + 0x1000u)   // a Kraken block barely grows; larger is not the checked case
#define PHASE_ALL 3                        // OodleLZ_Decode_ThreadPhaseAll

enum { N_NATIVE, N_VERIFIED, N_MISMATCH, N_BOTH_FAILED, F_OFF, F_SIZE, F_HEADER, F_PHASE, F_DICT, F_CALLBACK,
       F_BUFFER, F_OOZ, F_NOMEM, N_COUNT };
static const char *const names[N_COUNT] = {"native", "verified", "mismatch", "both-failed", "disabled", "size", "header",
                                           "phase", "dictionary", "callback", "buffer", "ooz-failed", "no-memory"};
static uint64_t counts[N_COUNT];
static int verify;            // ORBITALS_OODLE_VERIFY
static int disabled;          // after a mismatch: every block to the original
static uint64_t last_report;  // plat_now_ms of the last counter line
static int dirty;             // counts changed since that line

// Per host thread; nothing between filling them and using them can switch guest threads (no guest call).
static _Thread_local uint8_t *tl_in, *tl_out;

static void bump(int k) {
    __atomic_add_fetch(&counts[k], 1, __ATOMIC_RELAXED);
    __atomic_store_n(&dirty, 1, __ATOMIC_RELAXED);
}

static void report(int force) {
    uint64_t now = plat_now_ms(), last = __atomic_load_n(&last_report, __ATOMIC_RELAXED);
    if (!force && now - last < 1000) return;
    if (!__atomic_compare_exchange_n(&last_report, &last, now, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) return;
    __atomic_store_n(&dirty, 0, __ATOMIC_RELAXED);
    // "oodle: native N, verified N[, mismatch N][, both-failed N]; to the original: none | reason N, ..."
    char line[512];
    size_t n = 0;
    int others = 0;
    for (int k = 0; k < N_COUNT; k++) {
        uint64_t v = __atomic_load_n(&counts[k], __ATOMIC_RELAXED);
        if (k == F_OFF) n += (size_t)snprintf(line + n, sizeof line - n, "; to the original:");
        if (v || k < N_MISMATCH)
            n += (size_t)snprintf(line + n, sizeof line - n, "%s%s %llu", k < F_OFF ? (k ? ", " : "") :
                                  (others++ ? ", " : " "), names[k], (unsigned long long)v);
        if (n >= sizeof line) n = sizeof line - 1;
    }
    if (!others && n < sizeof line - 8) n += (size_t)snprintf(line + n, sizeof line - n, " none");
    rt_log("oodle: %s%s%s", line, verify ? " (verify)" : "",
           __atomic_load_n(&disabled, __ATOMIC_RELAXED) ? " (native path off after a mismatch)" : "");
}

void oodle_native_frame(void) {   // perf_present: the last counts of a burst, at most once a second
    if (__atomic_load_n(&dirty, __ATOMIC_RELAXED)) report(0);
}

void oodle_native_init(int verify_on) {
    verify = verify_on;
}

static int buffers(void) {
    if (!tl_in) tl_in = malloc(NATIVE_MAX_COMP + OOZ_SAFE_SPACE);
    if (!tl_out) tl_out = malloc(NATIVE_MAX_RAW + OOZ_SAFE_SPACE);
    return tl_in && tl_out;
}

// The checked case, or the reason it is not (a fallback counter).
static int eligible(const Cpu *c) {
    uint64_t comp = arg_x(c, 0), raw = arg_x(c, 2), dict = arg_x(c, 7);
    int64_t comp_len = (int64_t)arg_x(c, 1), raw_len = (int64_t)arg_x(c, 3);
    if (__atomic_load_n(&disabled, __ATOMIC_RELAXED)) return F_OFF;
    if (raw_len <= 0 || raw_len > NATIVE_MAX_RAW || comp_len < 2 || comp_len > NATIVE_MAX_COMP) return F_SIZE;
    if (!comp || !raw || comp >= RT_ADDRESS_LIMIT - (uint64_t)comp_len || raw >= RT_ADDRESS_LIMIT - (uint64_t)raw_len ||
        (comp < raw + (uint64_t)raw_len && raw < comp + (uint64_t)comp_len))
        return F_BUFFER;
    if ((int32_t)arg_x(c, 13) != PHASE_ALL) return F_PHASE;
    if (dict && dict != raw) return F_DICT;   // NULL or the output itself: no window before it
    if (arg_x(c, 9)) return F_CALLBACK;
    if (LD8(comp) != 0x8C || LD8(comp + 1) != 0x06) return F_HEADER;
    if (!buffers()) return F_NOMEM;
    return -1;
}

// ooz into tl_out from a padded copy of the input: the decoded size, or -1.
static int64_t decode(uint64_t comp, size_t comp_len, size_t raw_len) {
    memcpy(tl_in, (const void *)(uintptr_t)comp, comp_len);
    memset(tl_in + comp_len, 0, OOZ_SAFE_SPACE);
    int got = ooz_decompress(tl_in, comp_len, tl_out, raw_len);
    return got == (int)raw_len ? (int64_t)got : -1;
}

static void mismatch(uint64_t lr, size_t comp_len, size_t raw_len, int64_t original, int64_t native, int64_t first) {
    char site[96];
    if (__atomic_exchange_n(&disabled, 1, __ATOMIC_RELAXED)) return;   // one line: the first difference
    ldr_describe(lr - 4, site, sizeof site);
    rt_log("oodle: mismatch at %s: compressed %zu bytes, expected %zu, original returned %lld, ooz %lld, first "
           "different byte %lld; native path off for this session",
           site, comp_len, raw_len, (long long)original, (long long)native, (long long)first);
}

void oodle_native_call(Cpu *c) {   // the host function at patch page +0x118 (patches.c)
    int why = eligible(c);
    if (why >= 0) {
        bump(why);
        rt_call(c, OODLE_DECOMPRESS, 0);   // x0-x7 and the six stack arguments as the game left them
        report(0);
        return;
    }
    // read before any guest call: the original may change x0-x18
    uint64_t comp = arg_x(c, 0), raw = arg_x(c, 2), lr = c->x[30];
    size_t comp_len = (size_t)arg_x(c, 1);
    int64_t raw_len = (int64_t)arg_x(c, 3);
    if (verify) {
        // the original first: it may block and let another guest thread run on this host thread, which would reuse
        // tl_out; nothing of ours is live across it
        int64_t original = (int64_t)rt_call(c, OODLE_DECOMPRESS, 0);
        uint64_t keep = c->x[0];
        int64_t native = decode(comp, comp_len, (size_t)raw_len);
        if (native < 0 && original != raw_len) bump(N_BOTH_FAILED);
        else if (native != original) {
            bump(N_MISMATCH);
            mismatch(lr, comp_len, (size_t)raw_len, original, native, -1);
        } else {
            const uint8_t *g = (const uint8_t *)(uintptr_t)raw;
            int64_t i = 0;
            while (i < raw_len && g[i] == tl_out[i]) i++;
            if (i < raw_len) {
                bump(N_MISMATCH);
                mismatch(lr, comp_len, (size_t)raw_len, original, native, i);
            } else bump(N_VERIFIED);
        }
        if (__atomic_load_n(&counts[N_VERIFIED], __ATOMIC_RELAXED) == 1) report(1);   // the first block, at once
        ret_x(c, keep);
        report(0);
        return;
    }
    if (decode(comp, comp_len, (size_t)raw_len) < 0) {
        bump(F_OOZ);
        rt_call(c, OODLE_DECOMPRESS, 0);   // nothing written to the game's output: the original starts clean
        report(0);
        return;
    }
    memcpy((void *)(uintptr_t)raw, tl_out, (size_t)raw_len);
    ret_x(c, (uint64_t)raw_len);
    bump(N_NATIVE);
    if (__atomic_load_n(&counts[N_NATIVE], __ATOMIC_RELAXED) == 1) report(1);   // the first native block, at once
    else report(0);
}

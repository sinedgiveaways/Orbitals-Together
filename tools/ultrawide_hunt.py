"""Static hunt for Orbitals' Unreal aspect-ratio code (issue #38).

The ultrawide experiment (`feat/ultrawide-experiment`, commit 26ed347) widens the size
`FParse::Resolution` returns; the game then renders wider but keeps its horizontal field of
view, so the picture loses its top and bottom (Unreal's MaintainXFOV). Hor+ needs the
projection's X multiplier computed the other way, which means finding where the game decides
that - `FMinimalViewInfo::CalculateProjectionMatrixGivenView`, reached from
`ULocalPlayer::GetProjectionData`.

The binary keeps no cvar (`r.AspectRatioAxisConstraint` absent) and no static pointers to its
reflection names, so this tool scans the code for the compiled shape of that decision instead:

- a pair of reciprocal single-precision `fdiv` (the X and Y multipliers of the two
  constraint branches divide the same aspect and viewport aspect in both orders),
- a `fmov s, #1.0` next to each division (the multiplier the branch does not divide),
- integer sizes turned to float nearby (`scvtf`/`ucvtf`, the aspect comes from the viewport),
- an enum byte tested against 1 near the pair (`AspectRatioAxisConstraint` is an enum).

Run: `uv run tools/ultrawide_hunt.py --exefs game/exefs` (the sandbox of 10/12/2026 used the
`analysis-data` release's `exefs.7z`, main build d6e0cc0a51c1c792; the scans together leave
about thirty candidate functions, listed with `--pairs`/`--signals`).
"""
import argparse
import bisect
import struct
import sys
from collections import defaultdict
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "recomp"))

from module import Module  # noqa: E402

BASE = 0x7000000000
TEXT_END = None
WORDS = None


def fn_of(module, starts, off):
    i = bisect.bisect_right(starts, BASE + off) - 1
    return starts[i] - BASE if i >= 0 else None


def load(exefs):
    global TEXT_END, WORDS
    module = Module("main", str(Path(exefs) / "main"), BASE)
    TEXT_END = module.nso.text[0] + module.nso.text[1]
    WORDS = np.frombuffer(bytes(module.image[:TEXT_END]), dtype="<u4")
    starts = module.seeds()
    return module, starts


def where(mask):
    return np.nonzero(mask)[0]


def reciprocal_pairs(module, starts, max_gap=0x200):
    """Single-precision fdiv pairs with swapped operands, a fmov #1.0 near each."""
    w = WORDS
    is_fdiv = (w & 0xFFE0FC00) == 0x1E201800
    idx = where(is_fdiv)
    rn, rm = (w >> 5) & 31, (w >> 16) & 31
    fmov10 = where((w & 0xFFFFFFE0) == 0x1E2E1000)  # fmov s, #1.0

    def near(arr, i, dist):
        return bisect.bisect_right(arr, i + dist) > bisect.bisect_left(arr, i - dist)

    by_ops = defaultdict(list)
    for i in idx:
        by_ops[(int(rn[i]), int(rm[i]))].append(int(i))
    out, seen = [], set()
    for i in idx:
        key = (int(rn[i]), int(rm[i]))
        for j in by_ops.get((key[1], key[0]), []):
            if j > i and j - i < max_gap // 4 and near(fmov10, i, 20) and near(fmov10, j, 20):
                a, b = int(i) * 4, int(j) * 4
                if (a, b) not in seen:
                    seen.add((a, b))
                    out.append((a, b))
    return out


def signals(module, starts, pairs):
    """Filter pairs: integer-to-float converts near both divisions, an enum byte against 1."""
    w = WORDS
    ucvtf = where(((w & 0xFFFFFC00) == 0x1E220000) | ((w & 0xFFFFFC00) == 0x1E620000))
    ldrb = where((w & 0xFFC00000) == 0x39400000)
    cmp1 = where((w & 0xFFC0001F) == 0x7100001F)  # subs wzr, wn, #1

    def near(arr, i, dist):
        return bisect.bisect_right(arr, i + dist) > bisect.bisect_left(arr, i - dist)

    rows = []
    for a, b in pairs:
        i, j = a // 4, b // 4
        ok_enum = any(near(cmp1, l, 12) for l in ldrb[bisect.bisect_left(ldrb, i - 60):bisect.bisect_right(ldrb, i)])
        if not ok_enum:
            continue
        if not (near(ucvtf, i, 40) and near(ucvtf, j, 40)):
            continue
        rows.append((a, b, fn_of(module, starts, a)))
    return rows


def pi_over_180_refs(module, starts):
    """Code sites that load the pi/180 double (DegreesToRadians); 150 xrefs in this build."""
    w = WORDS
    buf = bytes(module.image)
    target = buf.find(struct.pack("<d", 3.141592653589793 / 180))
    refs = []
    for idx in where((w & 0x9F000000) == 0x90000000):
        w0 = int(w[idx])
        rd = w0 & 31
        immlo, immhi = (w0 >> 29) & 3, (w0 >> 5) & 0x7FFFF
        imm = (immhi << 2) | immlo
        if imm & (1 << 20):
            imm -= 1 << 21
        pc = int(idx) * 4
        page = (pc + (imm << 12)) & ~0xFFF
        if not page <= target < page + 0x1000:
            continue
        for j in range(idx + 1, min(idx + 50, len(w))):
            w2 = int(w[j])
            if (w2 & 0x9F000000) == 0x90000000:
                break
            if (w2 & 0xFFC00000) == 0xFD400000 and (w2 >> 5) & 31 == rd:
                if page + ((w2 >> 10) & 0xFFF) * 8 == target:
                    refs.append(pc)
                    break
    return target, refs


def strings(module, needle):
    buf = bytes(module.image)
    out, i = [], buf.find(needle)
    while i != -1:
        out.append(i)
        i = buf.find(needle, i + 1)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--exefs", required=True, help="directory holding the extracted main")
    ap.add_argument("--pairs", action="store_true", help="list every reciprocal pair")
    args = ap.parse_args()

    module, starts = load(args.exefs)
    print(f"main build {module.nso.build_id}, text 0x{TEXT_END:x}, {len(starts)} function seeds")

    for needle in (b"AspectRatioAxisConstraint", b"MaintainXFOV", b"r.AspectRatioAxisConstraint"):
        hits = strings(module, needle)
        print(f"{needle.decode()}: {len(hits)} occurrence(s)", [hex(o) for o in hits[:8]])

    target, refs = pi_over_180_refs(module, starts)
    print(f"pi/180 double at 0x{target:x}; {len(refs)} code refs")

    pairs = reciprocal_pairs(module, starts)
    print(f"{len(pairs)} reciprocal fdiv pairs (fmov #1.0 near each)")
    if args.pairs:
        for a, b in pairs:
            f = fn_of(module, starts, a)
            print(f"  main+0x{a:x} / main+0x{b:x} (fn main+0x{f:x})" if f else f"  main+0x{a:x} / main+0x{b:x}")

    rows = signals(module, starts, pairs)
    print(f"\n{len(rows)} pairs pass the enum + integer-size filters:")
    for a, b, f in rows:
        fa = hex(f) if f else "?"
        print(f"  main+0x{a:x} / main+0x{b:x} in fn main+{fa}" if f else f"  main+0x{a:x} / main+0x{b:x}")


if __name__ == "__main__":
    main()

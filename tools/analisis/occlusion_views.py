#!/usr/bin/env python3
"""Occlusion reports of a Vulkan dump, per view: how many each view's boxes made and how many read 0.

Why: chapter 12 (09/12/2026) lost walls in the left view of a split screen and not in the right one, with ~1 600 boxes in
the left view, 95 % reading 0, against ~300 in the right. A dump of the diagnostic mode (Shift+F9 or F7) writes
occlusion.txt, one line per report of the frame with its view (runtime/gfx/vk/exec/vk_exec_xfer.c), and oqdraws.txt, the
boxes' corners (runtime/gfx/vk/diag/vk_dump.c). This prints the per-view counts and how many of each view's boxes are
axis-aligned boxes (8 corners taking two values per axis), the first check that the boxes the game tests are sane.

Usage: uv run tools/analisis/occlusion_views.py DUMP_DIR [DUMP_DIR ...]
"""

import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

REPORT = re.compile(r"pass (\d+) draws (\d+) view (\w+): report addr 0x([0-9a-f]+), \d+ queries, samples (\d+)")
BOX = re.compile(r"pass (\d+) draw (\d+) .*\| v:(.*)")
CORNER = re.compile(r"(\d+):\(([-\d.e+]+) ([-\d.e+]+) ([-\d.e+]+)\)")


def summary(d: Path) -> None:
    occ = d / "occlusion.txt"
    if not occ.is_file():
        print(f"{d}: no occlusion.txt")
        return
    reports, zeros = Counter(), Counter()
    pass_view = {}
    for line in occ.read_text(errors="replace").splitlines():
        m = REPORT.match(line)
        if not m or m[4] == "0":  # addr 0: no CPU-visible memory, never read by the game
            continue
        view, samples = m[3], int(m[5])
        pass_view[m[1]] = view
        reports[view] += 1
        zeros[view] += samples == 0
    print(d)
    for view in sorted(reports):
        n, z = reports[view], zeros[view]
        print(f"  {view:5} view: {n:5} reports, {z:5} read 0 ({100 * z / n:.0f} %)")
    boxes = d / "oqdraws.txt"
    if not boxes.is_file():
        return
    shape = defaultdict(Counter)
    for line in boxes.read_text(errors="replace").splitlines():
        m = BOX.match(line)
        if not m or m[1] not in pass_view:
            continue
        pts = sorted((int(i), float(x), float(y), float(z)) for i, x, y, z in CORNER.findall(m[3]))
        for b in range(0, len(pts) - 7, 8):
            box = pts[b : b + 8]
            aabb = all(len({round(p[k], 1) for p in box}) <= 2 for k in (1, 2, 3))
            shape[pass_view[m[1]]]["axis-aligned" if aabb else "other"] += 1
    for view in sorted(shape):
        print(f"  {view:5} view boxes: " + ", ".join(f"{k} {v}" for k, v in sorted(shape[view].items())))


def main() -> None:
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for a in sys.argv[1:]:
        summary(Path(a))


if __name__ == "__main__":
    main()

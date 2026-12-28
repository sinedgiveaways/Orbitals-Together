"""The present pacer's trim (runtime/gfx/nvn/api/nvn_api_obj.c pace, ORBITALS_PACE_TRIM): a wait between a finished
frame and its present slot that stays frame after frame goes away within about a second, and nothing else changes.

Why: the slots restart from a late frame and the game then runs at their rate, so after a hitch a fixed wait could
stay until the next hitch, up to a whole period of input delay (Liftoff's measure on an RTX 5070 laptop: about 29 ms at
30 FPS; the idea from Dimi-Sama/OrbitalsPCRecomp edb42a3f6, no code). The function is cut from the real source and
built alone with a stand-in for RT_KNOB_ON; frames arrive at a fixed cadence with a fixed offset to their slots.

Usage: uv run pytest tests/test_pace_trim.py
"""

import os
import re
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "runtime/gfx/nvn/api/nvn_api_obj.c"

HARNESS = r"""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define RT_KNOB_ON(mode) (mode)
%s
// prints the wait of the frames 1, 8, 9, 40 and 100
int main(int argc, char **argv) {
    pace_trim = atoi(argv[1]);
    uint64_t period = strtoull(argv[2], NULL, 10), offset = strtoull(argv[3], NULL, 10);
    uint64_t target = 0;
    uint32_t early = 0;
    pace(&target, &early, 1000000000ull, period);   // the frame after a hitch sets the phase
    // the game's frames come at its own fixed cadence (the 60 Hz vsync thread), each `offset` before the slot the
    // pacer gave the frame after the hitch
    for (int f = 1; f <= 100; f++) {
        uint64_t ready = 1000000000ull + (uint64_t)f * period - offset;
        uint64_t wait = pace(&target, &early, ready, period);
        if (f == 1 || f == 8 || f == 9 || f == 40 || f == 100) printf("%%d %%llu\n", f, (unsigned long long)wait);
    }
    return 0;
}
"""


@pytest.fixture(scope="module")
def exe(tmp_path_factory: pytest.TempPathFactory) -> Path:
    cc = os.environ.get("CC") or shutil.which("clang") or shutil.which("cc")
    if not cc:
        pytest.skip("no C compiler")
    text = SOURCE.read_text()
    m = re.search(r"#define PACE_TRIM_FRAMES.*?\n}\n", text, re.S)
    assert m, "pace() not found in nvn_api_obj.c"
    work = tmp_path_factory.mktemp("pace")
    (work / "t.c").write_text(HARNESS % m.group(0))
    out = work / "t"
    subprocess.run([*cc.split(), "-std=gnu17", "-O1", "-Wall", "-Werror", str(work / "t.c"), "-o", str(out)], check=True)
    return out


def waits(exe: Path, trim: int, period_ms: float, offset_ms: float) -> dict[int, float]:
    r = subprocess.run([str(exe), str(trim), str(int(period_ms * 1e6)), str(int(offset_ms * 1e6))],
                       capture_output=True, text=True, check=True)  # fmt: skip
    return {int(f): int(w) / 1e6 for f, w in (line.split() for line in r.stdout.splitlines())}


def test_a_wait_that_stays_goes_in_about_a_second(exe: Path) -> None:
    w = waits(exe, 1, 33.333, 29.0)   # 30 FPS, each frame ready 29 ms before its slot (Liftoff's case)
    assert w[1] == pytest.approx(29.0, abs=0.01) and w[8] < w[1]   # trimmed from the 8th frame in a row
    assert w[40] == pytest.approx(3.0, abs=0.01)   # down to the floor in about 26 frames (under a second)
    assert w[100] == pytest.approx(3.0, abs=0.01)  # and kept there: the trim never goes under it


def test_without_the_trim_the_wait_stays(exe: Path) -> None:
    w = waits(exe, 0, 33.333, 29.0)
    assert w[100] == pytest.approx(29.0, abs=0.01)


def test_a_short_wait_is_left_alone(exe: Path) -> None:
    w = waits(exe, 1, 33.333, 2.0)   # under the 3 ms floor: the console's own slack
    assert w[1] == w[100] == pytest.approx(2.0, abs=0.01)

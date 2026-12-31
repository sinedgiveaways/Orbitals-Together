"""runtime/platform/win32_fs.c write_all, cut from the real source and built with a WriteFile that records each call: a
write of 4 GiB or more goes in pieces of 1 GiB, and stops at a short one.

Why: WriteFile takes a DWORD count; plat_file_write passed (DWORD)n, so a file of 4 GiB or more wrote n mod 2^32 bytes
and failed. The setup could not unpack Orbitals-Switch2.ucas (6.6 GB) from a .nup used in place ("unpack:
Orbitals/Content/Paks/Orbitals-Switch2.ucas: cannot write"): #255, then the maintainer's Windows 11, 31/12/2026.

Usage: uv run pytest tests/test_win32_fs.py
"""

import re
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "runtime/platform/win32_fs.c"

HARNESS = r"""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef void *HANDLE;
typedef uint32_t DWORD;
typedef int BOOL;
static int calls, short_at = -1;
static BOOL WriteFile(HANDLE h, const void *p, DWORD want, DWORD *put, void *o) {
    (void)h, (void)p, (void)o;
    printf("%u\n", want);   /* nothing is read: p need not point at real memory */
    *put = calls++ == short_at ? want / 2 : want;
    return 1;
}
%CUT%
int main(int argc, char **argv) {
    unsigned long long n = strtoull(argv[1], 0, 10);
    if (argc > 2) short_at = atoi(argv[2]);
    printf("ok %d\n", write_all(0, (const void *)(uintptr_t)4096, (size_t)n));
    return 0;
}
"""


def cut() -> str:
    src = SOURCE.read_text(encoding="utf-8")
    m = re.search(r"#define WRITE_PIECE .*?\nstatic int write_all\(.*?\n}\n", src, re.S)
    assert m, "write_all not found in win32_fs.c"
    return m.group(0)


@pytest.fixture(scope="module")
def exe(tmp_path_factory: pytest.TempPathFactory) -> Path:
    cc = shutil.which("clang") or shutil.which("cc") or shutil.which("gcc")
    if not cc:
        pytest.skip("no C compiler")
    d = tmp_path_factory.mktemp("win32_fs")
    (d / "t.c").write_text(HARNESS.replace("%CUT%", cut()), encoding="utf-8")
    subprocess.run([cc, "-O1", "-Wall", "-Werror", str(d / "t.c"), "-o", str(d / "t")], check=True)
    return d / "t"


def run(exe: Path, *args: object) -> list[str]:
    return subprocess.run([str(exe), *map(str, args)], capture_output=True, text=True, check=True).stdout.split()


GIB = 1 << 30


def test_a_file_past_4_gib_goes_in_pieces_of_1_gib(exe: Path) -> None:
    n = 6893894493 - 1  # about the .ucas of the report
    out = run(exe, n)
    assert out[-1] == "1" and out[-2] == "ok"
    pieces = list(map(int, out[:-2]))
    assert sum(pieces) == n and max(pieces) == GIB and all(p > 0 for p in pieces)


def test_a_small_write_is_one_call(exe: Path) -> None:
    assert run(exe, 1000) == ["1000", "ok", "1"]
    assert run(exe, 0) == ["ok", "1"]


def test_a_short_write_fails(exe: Path) -> None:
    assert run(exe, 3 * GIB, 1)[-2:] == ["ok", "0"]

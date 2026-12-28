"""tools/build/check_names.py: the sister game MKW Together, named on purpose in the F1 menu's Together tab, is no
leftover of the old names, while every other spelling still fails the build (the owner, 28/12/2026).

Usage: uv run pytest tests/test_check_names.py
"""

import importlib.util
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("check_names", ROOT / "tools/build/check_names.py")
check_names = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check_names)


def hits(tmp_path: Path, data: bytes) -> list[str]:
    f = tmp_path / "orbitals-together.exe"
    f.write_bytes(b"\x00" * 16 + data)   # NUL bytes: scanned as a binary, as the built program is
    found, _ = check_names.scan(f)
    return [snip for _, snip in found]


def test_the_together_tab_strings_pass(tmp_path: Path) -> None:
    tab = b"MKW Together\x00https://github.com/sinedgiveaways/mkw-remote-together\x00Orbitals Together\x00"
    assert hits(tmp_path, tab) == []
    assert hits(tmp_path, "MKW Together".encode("utf-16le") + b"\x00\x00") == []


def test_other_spellings_still_count(tmp_path: Path) -> None:
    assert hits(tmp_path, b"\x00MKW_GPU\x00")
    assert hits(tmp_path, b"\x00mkw-recomp\x00")
    assert hits(tmp_path, b"\x00Mario Kart World\x00")
    assert hits(tmp_path, b"\x00mkw together\x00")   # not the title's own spelling
    assert len(hits(tmp_path, b"MKW Together\x00 MKW \x00")) == 1   # beside the title, a bare MKW still counts

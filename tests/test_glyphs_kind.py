"""The in-game prompts follow the chosen pad layout, not only the pad's labels.

Why: MKW's prompts are its picture-font sheet, redrawn per icon set (glyphs_kind). The set followed the controller's
physical labels alone, so with the Xbox layout forced on a Nintendo-labelled pad the inputs swapped but every prompt in
game stayed the game's (the Liftoff behaviour the build lacked, issue raised by a tester 12/12/2026): the sheet now
follows the layout in effect too. Compile glyphs.c with real cfg.c and glyph_draw.c and stubs for the input layer; no
game, SDL or GPU is needed.
Usage: uv run pytest tests/test_glyphs_kind.py
"""

import os
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]

NINTENDO, XBOX, PLAYSTATION = 0, 1, 2


@pytest.fixture(scope="module")
def glyphs_probe(tmp_path_factory: pytest.TempPathFactory) -> Path:
    cc = shutil.which("clang") or shutil.which("cc")
    if not cc:
        pytest.skip("no C compiler")
    exe = tmp_path_factory.mktemp("glyphs") / "probe"
    inc = [f"-I{ROOT / 'runtime'}", f"-I{ROOT / 'runtime/input'}", f"-I{ROOT / 'runtime/ui/glyphs'}",
           f"-I{ROOT / 'runtime/core/base'}"]
    sources = [ROOT / "tests/c/t_glyphs.c", ROOT / "runtime/ui/glyphs/glyphs.c",
               ROOT / "runtime/ui/glyphs/glyph_draw.c"]
    cmd = [cc, "-O1", *inc, *map(str, sources), "-o", str(exe)]
    if os.name != "nt":
        cmd.append("-lm")
    subprocess.run(cmd, check=True)
    return exe


def probe(glyphs_probe: Path, south: str, east: str, layout: str, **overrides: str) -> dict[str, str]:
    env = {k: v for k, v in os.environ.items() if not k.startswith(("ORBITALS_", "TEST_"))}
    env.update(overrides)
    p = subprocess.run([str(glyphs_probe), south, east, layout], env=env, check=True, capture_output=True, text=True)
    return dict(line.split("=", 1) for line in p.stdout.splitlines())


def test_a_nintendo_labelled_pad_under_the_xbox_layout_prompts_xbox(glyphs_probe: Path) -> None:
    # east A (a Switch pad) with the layout in effect Xbox: the inputs already played as Xbox, the prompts follow now
    assert probe(glyphs_probe, "B", "A", "xbox")["kind"] == str(XBOX)
    assert probe(glyphs_probe, "B", "A", "nintendo")["kind"] == str(NINTENDO)


def test_an_xbox_labelled_pad_keeps_its_honest_icons(glyphs_probe: Path) -> None:
    # east B (an Xbox pad): the layout cannot make the game's sheet the truth, Xbox labels stay Xbox icons
    assert probe(glyphs_probe, "A", "B", "nintendo")["kind"] == str(XBOX)
    assert probe(glyphs_probe, "A", "B", "xbox")["kind"] == str(XBOX)


def test_a_playstation_pad_keeps_the_cross(glyphs_probe: Path) -> None:
    # south cross is the truest label, before the layout
    assert probe(glyphs_probe, "CROSS", "CIRCLE", "nintendo")["kind"] == str(PLAYSTATION)
    assert probe(glyphs_probe, "CROSS", "CIRCLE", "xbox")["kind"] == str(PLAYSTATION)


def test_no_gamepad_stays_xbox(glyphs_probe: Path) -> None:
    assert probe(glyphs_probe, "NONE", "NONE", "none")["kind"] == str(XBOX)


def test_the_icons_setting_still_wins_over_the_layout(glyphs_probe: Path) -> None:
    # ORBITALS_BUTTON_ICONS is the explicit choice: an auto Nintendo-labelled pad under the Xbox layout
    assert probe(glyphs_probe, "B", "A", "xbox", ORBITALS_BUTTON_ICONS="nintendo")["kind"] == str(NINTENDO)
    assert probe(glyphs_probe, "B", "A", "nintendo", ORBITALS_BUTTON_ICONS="xbox")["kind"] == str(XBOX)


def test_the_sheet_is_uploaded_again_when_the_layout_flips(glyphs_probe: Path) -> None:
    # glyphs_generation hashes the icon set with the bindings: a kind change re-uploads the sheet
    nintendo = probe(glyphs_probe, "B", "A", "nintendo")["generation"]
    xbox = probe(glyphs_probe, "B", "A", "xbox")["generation"]
    assert nintendo != xbox

"""TXQ TEX_HEADER_TEXTURE_TYPE (sm86/translate/glsl/tex.py txq_type, head.py txqms_): the sample count of a texture.

Why: d4d47854dc02 (the setup's dump, 08/12/2026) compares the value to 1 and loops TLD.2D.MS fetches of the same
texture around them: the header field answers the sample count there, 1 = not multisample. The translator refused the
program (only TEX_HEADER_DIMENSION was handled); the field's exact meaning on the console is not confirmed, a
non-multisample texture reads 1 either way. Guessed multisample like txq's sampler2D: a later TEX/TLD corrects the
type, and head.py's txqms_ answers 1 where the type is not 2DMS (textureSamples needs it). No game data: the
instructions are made up, with the fields the translator reads.
"""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sm86/translate"))
from glsl.common import Unsupported  # noqa: E402
from glsl.core import Builder  # noqa: E402
from glsl.head import declarations  # noqa: E402

RZ = 255


class Slot:
    width = 16


class Item:
    def __init__(self, value: int = 0, symbols: list[str] | None = None, slot_values: list | None = None) -> None:
        self.value, self.symbols, self.slot_values = value, symbols or [], slot_values or []


class Insn:
    """An instruction as the translator reads it: op, class, fields (Insn of sm86/translate/program.py)."""

    def __init__(self, op: str, cls: str = "x", sym: dict | None = None, **v) -> None:
        self.op, self.cls, self.pc = op, cls, 0
        self.f = {k: Item(x) for k, x in v.items()}
        for k, s in (sym or {}).items():
            self.f[k] = Item(0, [s])

    def v(self, name: str, default: int | None = None) -> int:
        if name in self.f:
            return self.f[name].value
        if default is None:
            raise KeyError(name)
        return default

    def sv(self, name: str) -> int:
        return self.v(name)

    def sym(self, name: str) -> str:
        it = self.f.get(name)
        return it.symbols[0] if it is not None and it.symbols else ""

    def has(self, name: str) -> bool:
        return name in self.f


def txq_type(rd: int = 8, wmsk: int | None = None) -> Insn:
    # the bound form (tex.py tex_key): the handle at c[bank5][tsPtrIdx * 4]
    return Insn("TXQ", "txq_scr_", sym={"query": "TEX_HEADER_TEXTURE_TYPE"}, bank5=5, tsPtrIdx=2, Rd=rd, Rd2=RZ,
                **({} if wmsk is None else {"wmsk": wmsk}))


def test_txq_type_gives_the_sample_count_of_a_guessed_2dms():
    b = Builder(None, "ps")
    out = b.txq(txq_type())   # the default wmsk: Rd and Rd + 1, Rd2 is RZ
    assert out == "{ r8 = txqms_5_2(); r9 = txqms_5_2(); }"
    assert b.textures[(5, 2)] == "sampler2DMS" and (5, 2) in b.txq_guess and (5, 2) in b.txq_ms
    assert "int txqms_5_2() { return textureSamples(t5_2); }" in declarations(b, "ps", None)


def test_a_type_corrected_to_a_non_ms_texture_reads_1():
    b = Builder(None, "ps")
    b.txq(txq_type())
    b.set_tex((5, 2), "sampler2D")   # a later TEX (a filtered sample) corrected the guess (tex.py set_tex)
    assert "int txqms_5_2() { return 1; }" in declarations(b, "ps", None)


def test_every_masked_component_takes_the_value():
    b = Builder(None, "ps")
    out = b.txq(txq_type(rd=10, wmsk=0b0011))
    assert out == "{ r10 = txqms_5_2(); r11 = txqms_5_2(); }" and {10, 11} <= b.regs


def test_unknown_query_refused():
    b = Builder(None, "ps")
    i = Insn("TXQ", "txq_scr_", sym={"query": "TEX_HEADER_LOD"}, bank5=5, tsPtrIdx=2, Rd=8, Rd2=RZ)
    with pytest.raises(Unsupported):
        b.txq(i)


def test_txq_dimension_still_translates():
    # the query that existed before: an earlier version of this change left txq without a body for it (it returned None)
    b = Builder(None, "ps")
    i = Insn("TXQ", "txq_scr_", sym={"query": "TEX_HEADER_DIMENSION"}, bank5=5, tsPtrIdx=2, Rd=8, Rd2=RZ, Ra=RZ, wmsk=0b0011)
    out = b.txq(i)
    assert out == "{ ivec3 sz = txqsz_5_2(int(0u)); r8 = uint(sz[0]); r9 = uint(sz[1]); }"
    assert b.textures[(5, 2)] == "sampler2D" and (5, 2) in b.txq_tex and (5, 2) not in b.txq_ms

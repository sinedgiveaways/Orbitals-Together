"""A texture handle loaded by a guarded ULDC (sm86/translate/glsl/mem.py uldc, tex.py tex_key): which texture a TEX takes.

Why: `ULDC UR4, c[3][0x8]; @UP4 ULDC UR4, c[3][0x10]; TEX URc=UR4` holds c[3][0x8] where UP4 is false and c[3][0x10]
where it is true. uldc records the guarded word as unguarded, so an unguarded TEX takes c[3][0x10] also where UP4 is
false (found on the owner's dump of Orbitals' programs, 07/12/2026): a known issue, pinned here as it is. Refusing it
(the xfail tests) also refused 12 of the 23 432 programs the translator gets right today: there a branch, not a
predicate, keeps the !UP4 lanes away from the TEX (`@!P0 BRA` after `UP0 = VOTEU.ANY P0`), and the translator does not
know which predicate holds at the start of a block. The fix waits for that. No game data: the instructions are made
up, with the fields the translator reads.
"""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sm86/translate"))
from glsl.common import Unsupported  # noqa: E402
from glsl.core import Builder  # noqa: E402

PT, URZ = 7, 63


class Slot:
    width = 16


class Item:
    def __init__(self, value: int = 0, symbols: list[str] | None = None, slot_values: list | None = None) -> None:
        self.value, self.symbols, self.slot_values = value, symbols or [], slot_values or []


class Insn:
    """An instruction as the translator reads it: op, class, fields (Insn of sm86/translate/program.py)."""

    def __init__(self, op: str, cls: str = "x", const: tuple[int, int] | None = None, sym: dict | None = None, **v) -> None:
        self.op, self.cls, self.pc = op, cls, 0
        self.f = {k.replace("_not", "@not"): Item(x) for k, x in v.items()}
        for k, s in (sym or {}).items():
            self.f[k] = Item(0, [s])
        if const is not None:   # c[bank][byte]
            self.f["ConstBankAddress0"] = Item(0, [], [(Slot(), const[0]), (Slot(), const[1])])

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


def uldc(ur: int, byte: int, up: int | None = None) -> Insn:
    guard = {} if up is None else {"UPg": up, "UPg_not": 0}
    return Insn("ULDC", "uldc_const__RCR", const=(3, byte), sym={"sz": "32"}, URd=ur, **guard)


def run(seq: list[Insn], tex: Insn):
    """The translation loop's order (core.py): each instruction, then its tracking; then the TEX's texture key."""
    b = Builder(None, "ps")
    for i in seq:
        if i.op == "ULDC":
            b.uldc(i)
        b.track_ssbo(i)
    return b.tex_key(tex)


def tex(ur: int, pg: int = PT) -> Insn:
    return Insn("TEX", "tex_scr_urc_", sym={"lodlc": "LZ"}, URc=ur, Rb=20, Pg=pg, Pg_not=0)


SET_UP4 = Insn("UISETP", UPu=4)
P3_IS_UP4 = Insn("PLOP3", "plop3_lut_2out_uniform_", Pu=3, Pp=PT, Pq=PT, UPr=4, uimm8=0x80)


def test_unguarded_tex_takes_the_guarded_word_known_issue():
    # what the translator does today: word 4 (c[3][0x10]) for every lane, also where UP4 is false and the register
    # holds c[3][0x8] (word 2)
    assert run([uldc(4, 0x8), SET_UP4, uldc(4, 0x10, up=4)], tex(4)) == (3, 4)


@pytest.mark.xfail(strict=True, reason="a guarded ULDC is recorded as unguarded (module docstring)")
def test_unguarded_tex_does_not_take_the_guarded_word():
    # where UP4 is false the register holds c[3][0x8] (word 2): the guarded word (word 4) is not every lane's texture
    with pytest.raises(Unsupported):
        run([uldc(4, 0x8), SET_UP4, uldc(4, 0x10, up=4)], tex(4))


def test_tex_under_a_copy_of_the_guard_takes_the_guarded_word():
    assert run([uldc(4, 0x8), SET_UP4, P3_IS_UP4, uldc(4, 0x10, up=4)], tex(4, pg=3)) == (3, 4)


@pytest.mark.xfail(strict=True, reason="a guarded ULDC is recorded as unguarded (module docstring)")
def test_guard_written_again_before_the_copy_is_refused():
    with pytest.raises(Unsupported):
        run([uldc(4, 0x8), SET_UP4, uldc(4, 0x10, up=4), Insn("UISETP", UPu=4), P3_IS_UP4], tex(4, pg=3))


def test_unguarded_uldc_is_every_lane_s_texture():
    assert run([uldc(4, 0x8)], tex(4)) == (3, 2)


def test_guarded_pair_under_the_same_guard():
    # @UP4 ULDC UR7; ULDC UR11; @UP4 ULOP3 UR10 = UR7 | UR11; P3 = UP4; @P3 TEX (35a9811c0d011b41's shape)
    ulop = Insn("ULOP3", "ulop3_lut__URURUR_URURUR", URd=10, URa=7, URb=11, URc=URZ, imm8=0xFC, UPg=4, UPg_not=0)
    seq = [SET_UP4, uldc(7, 0x18, up=4), uldc(11, 0x90), ulop, P3_IS_UP4]
    b = Builder(None, "ps")
    for i in seq:
        if i.op == "ULDC":
            b.uldc(i)
        b.track_ssbo(i)
    key = b.tex_key(tex(10, pg=3))
    assert key[0] == 3 and key[1] & 0xFFFF == 6 and b.tex_h2[key] == 0x90 // 4

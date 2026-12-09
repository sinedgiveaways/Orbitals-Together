"""Which CALL/RET pairs are copied into their calls (sm86/translate/glsl/subroutines.py calls), and which CALLs stay
the plain jump the switch form has always run them as.

Why: ptxas also lowers short tails into predicated calls used as jumps (Orbitals' cs d5a7447d…, issue #25, 11/12/2026):
`@!P0 CALL stub; BRA back`, the stub falling on into the next call and no return address set before either. calls()
refused the whole program for one such CALL, and with it the one provable CALL/RET pair went to waste: the program
stayed a `switch (pc)`, the form AMD's compiler takes about a second a dispatch on. Only the pairs that fit are copied
now; the other CALLs keep their jump. No game data: the instructions are made up, with the fields the translator reads.

Usage: uv run pytest tests
"""

import sys
from pathlib import Path


sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sm86/translate"))
import flow  # noqa: E402
import flow_sim  # noqa: E402
from glsl import subroutines  # noqa: E402


class Slot:
    width = 24


class Item:
    def __init__(self, value: int = 0, symbols: list[str] | None = None) -> None:
        self.value, self.symbols = value, symbols or []
        self.slot_values = [(Slot(), value)]


class Cls:
    def __init__(self, name: str) -> None:
        self.name = name


class Decoded:
    def __init__(self, mnemonic: str, cls: str) -> None:
        self.mnemonic, self.cls = mnemonic, Cls(cls)


class Insn:
    """An instruction as subroutines.calls reads it (Insn of sm86/translate/program)."""

    def __init__(self, pc: int, op: str, cls: str, **f) -> None:
        self.pc, self.word = pc, 0
        self.d = Decoded(op, cls)
        self.f = {k: (v if isinstance(v, Item) else Item(v)) for k, v in f.items()}

    @property
    def op(self) -> str:
        return self.d.mnemonic

    @property
    def cls(self) -> str:
        return self.d.cls.name

    def v(self, name: str, default: int | None = None) -> int:
        iv = self.f.get(name)
        if iv is None:
            if default is None:
                raise KeyError(f"{self.cls}: no field {name}")
            return default
        return iv.value

    def sv(self, name: str) -> int:
        """A field as a signed integer of its encoded width (branch offsets), as Insn.sv does."""
        iv = self.f[name]
        width = sum(slot.width for slot, _ in iv.slot_values)
        v = iv.value
        return v - (1 << width) if v >> (width - 1) & 1 else v

    def sym(self, name: str) -> str:
        iv = self.f.get(name)
        return iv.symbols[0] if iv is not None and iv.symbols else ""

    def has(self, name: str) -> bool:
        return name in self.f


def mov_r6_imm(pc: int, imm: int) -> Insn:
    return Insn(pc, "MOV", "mov__RI", Rd=6, Sb=imm)


def call(pc: int, target: int, pg: int | None = None, pg_not: bool = False) -> Insn:
    f: dict = {"Sa": Item((target - pc - 16) // 4)}
    if pg is not None:
        f["Pg"], f["Pg@not"] = Item(pg), Item(1 if pg_not else 0)
    return Insn(pc, "CALL", "call_abs_", **f)


def bra(pc: int, target: int) -> Insn:
    return Insn(pc, "BRA", "bra_", sImm=Item((target - pc - 16) // 4))


def ret(pc: int) -> Insn:
    return Insn(pc, "RET", "ret_rel_", Ra=6, Ra_offset=Item(0), addr=Item(0, ["REL"]), depth=Item(0, ["NODEC"]))


def exit_(pc: int) -> Insn:
    return Insn(pc, "EXIT", "exit_")


def stub(pc: int) -> Insn:
    return Insn(pc, "IADD3", "iadd3_", Rd=0)


def d5_shape(second_ret: bool = False) -> list[Insn]:
    """cs d5a7447d's tail, cut down: a provable CALL 1/RET 13 pair, and two predicated CALLs used as jumps over the
    back edges ( 5 -> 7 over 6, 8 -> 10 over 9 )."""
    insns = [
        mov_r6_imm(0x00, 0x20),
        call(0x10, 0xC0),
        stub(0x20),
        stub(0x30),
        stub(0x40),
        call(0x50, 0x70, pg=0, pg_not=True),
        bra(0x60, 0x40),
        stub(0x70),
        call(0x80, 0xA0, pg=0),
        bra(0x90, 0x30),
        stub(0xA0),
        exit_(0xB0),
        stub(0xC0),
        ret(0xD0),
    ]
    if second_ret:
        insns.append(ret(0xE0))
    return insns


def test_a_predicated_call_does_not_refuse_the_provable_pair():
    assert subroutines.calls(d5_shape()) == {1: (12, 13)}


def test_a_call_jump_into_a_body_still_refuses():
    # the predicated CALL at 5 into the body [12, 13): after the splice its jump would land in a caller's copy
    insns = d5_shape()
    insns[5] = call(0x50, 0xC0, pg=0, pg_not=True)
    assert subroutines.calls(insns) is None


def test_a_ret_no_call_takes_back_still_refuses():
    assert subroutines.calls(d5_shape(second_ret=True)) is None


def test_the_left_alone_calls_and_the_copy_structure_together():
    # the shape above translated: the CALL 1/RET 13 pair copied after the call (splice), the predicated CALLs left as
    # branches, the two back edges the loops of the switch form. flow_flags structures it and it runs as the graph.
    stmts = ["r6 = 0x20u;", "", "x2;", "x3;", "x4;", "", "", "x7;", "", "", "x10;", "return;", "d;", ""]
    branches = {5: (7, "!p0"), 6: (4, None), 8: (10, "p0"), 9: (3, None)}
    s2, b2 = subroutines.splice(stmts, branches, {1: (12, 13)})
    assert s2 == ["r6 = 0x20u;", "", "d;", "x2;", "x3;", "x4;", "", "", "x7;", "", "", "x10;", "return;", "", ""]
    assert b2 == {6: (8, "!p0"), 7: (5, None), 9: (11, "p0"), 10: (4, None)}
    lines = flow.structure(s2, b2)
    assert not any("switch" in x for x in lines)
    import flow_flags

    mk, nb = flow_sim.markers(s2), flow_sim.named(b2)
    assert flow_sim.diff(mk, nb, flow_flags.structure(mk, nb), 64) is None

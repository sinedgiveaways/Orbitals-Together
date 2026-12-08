"""A texture handle found by the definitions that reach the TEX (sm86/translate/glsl/handle_flow.py).

Why: the trace in listing order read `MOV R5, c[3][0x10]` on one branch and a float written on another branch listed
after it as "lanes hold FFMA, no handle"; the TEX is reached with the handle or with the float. The programs are made up
(no game data), with the fields the translator reads.
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sm86/translate"))
from glsl.core import Builder  # noqa: E402

RZ = 255


class Slot:
    width = 16


class Item:
    def __init__(self, value: int = 0, symbols: list[str] | None = None, slot_values: list | None = None) -> None:
        self.value, self.symbols, self.slot_values = value, symbols or [], slot_values or []


class Insn:
    """An instruction as the translator reads it (Insn of sm86/translate/program.py)."""

    def __init__(self, pc: int, op: str, cls: str = "x", const: tuple[int, int] | None = None, **v) -> None:
        self.op, self.cls, self.pc = op, cls, pc
        self.f = {k: Item(x) for k, x in v.items()}
        if const is not None:
            self.f["ConstBankAddress0"] = Item(0, slot_values=[(0, const[0]), (Slot(), const[1])])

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


def mov_c(pc: int, rd: int, bank: int, byte: int, **g) -> Insn:
    return Insn(pc, "MOV", "mov__RC", const=(bank, byte), Rd=rd, **g)


def ffma(pc: int, rd: int, **g) -> Insn:
    return Insn(pc, "FFMA", "ffma__RRR_RRR", Rd=rd, Ra=1, Rb=2, Rc=3, **g)


def bra(pc: int, target: int, **g) -> Insn:
    return Insn(pc, "BRA", "bra_", sImm=(target - pc - 16) // 4, **g)


def tex(pc: int, rb: int) -> Insn:
    return Insn(pc, "TEX", "tex_scr_b_noConst_", Rd=20, Rd2=RZ, Ra=10, Rb=rb)


def nop(pc: int) -> Insn:
    return Insn(pc, "NOP", "nop_")


def key_of(prog: list[Insn], reg: int = 5):
    b = Builder(None, "ps")
    b.insns = prog
    return b.flow_handle(prog[-1], reg)


def diamond(a: Insn, bb: Insn) -> list[Insn]:
    """a on one branch, bb on the other, listed after it; both reach the TEX at 0x60."""
    return [bra(0x00, 0x40, Pg=0), a, bra(0x20, 0x60), nop(0x30), bb, nop(0x50), tex(0x60, 5)]


def test_a_handle_and_a_float_on_two_branches_is_the_handle():
    prog = diamond(mov_c(0x10, 5, 3, 0x10), ffma(0x40, 5))
    assert key_of(prog) == (3, 4)


def test_the_float_listed_first_gives_the_same():
    prog = [bra(0x00, 0x40, Pg=0), ffma(0x10, 5), bra(0x20, 0x60), nop(0x30), mov_c(0x40, 5, 3, 0x10), nop(0x50),
            tex(0x60, 5)]
    assert key_of(prog) == (3, 4)


def test_two_different_handles_are_not_decided_here():
    assert key_of(diamond(mov_c(0x10, 5, 3, 0x10), mov_c(0x40, 5, 3, 0x20))) is None


def test_a_zero_or_an_integer_is_not_a_float():
    zero = Insn(0x40, "MOV", "mov__RR", Rd=5, Rb=RZ)
    assert key_of(diamond(mov_c(0x10, 5, 3, 0x10), zero)) is None
    imm = Insn(0x40, "MOV", "mov__RI", Rd=5, Sb=12)
    assert key_of(diamond(mov_c(0x10, 5, 3, 0x10), imm)) is None


def test_only_floats_are_no_handle():
    assert key_of(diamond(ffma(0x10, 5), ffma(0x40, 5))) is None


def test_a_path_that_never_writes_the_register_is_refused():
    prog = [bra(0x00, 0x40, Pg=0), mov_c(0x10, 5, 3, 0x10), bra(0x20, 0x60), nop(0x30), nop(0x40), nop(0x50),
            tex(0x60, 5)]
    assert key_of(prog) is None


def test_a_guarded_write_does_not_end_the_path():
    prog = [mov_c(0x00, 5, 3, 0x10), ffma(0x10, 5, Pg=0), tex(0x20, 5)]
    assert key_of(prog) == (3, 4)   # the handle reaches where the guard is false, the float where it holds


def test_a_copy_and_an_or_of_two_words_are_followed():
    prog = [mov_c(0x00, 6, 3, 0x10), Insn(0x10, "LOP3", "lop3_lut__RCR_RCR", const=(3, 0x18), Rd=7, Ra=6, Rc=RZ, imm8=0xFC),
            Insn(0x20, "MOV", "mov__RR", Rd=5, Rb=7), tex(0x30, 5)]
    b = Builder(None, "ps")
    b.insns = prog
    key = b.flow_handle(prog[-1], 5)
    assert key is not None and key[0] == 3 and b.tex_h2[key] == 0x18 // 4   # the pair of words, as or_key makes it


def test_a_computed_jump_gives_up():
    prog = diamond(mov_c(0x10, 5, 3, 0x10), ffma(0x40, 5))
    prog.insert(1, Insn(0x08, "BRX", "brx_"))
    assert key_of(prog) is None


def test_a_helper_called_from_two_places_is_followed():
    # 0x00 MOV R5 = c; 0x10 CALL helper; 0x20 TEX; ... 0x40 helper: FFMA R5; RET.  The RET returns after the CALL
    prog = [mov_c(0x00, 5, 3, 0x10), Insn(0x10, "CALL", "call_", Sa=(0x40 - 0x20) // 4), tex(0x20, 5), nop(0x30),
            ffma(0x40, 5, Pg=0), Insn(0x50, "RET", "ret_")]
    b = Builder(None, "ps")
    b.insns = prog
    assert b.flow_handle(prog[2], 5) == (3, 4)   # the helper writes a float under a guard: the handle or the float
    prog[4] = Insn(0x40, "MOV", "mov__RI", Rd=5, Sb=7, Pg=0)   # an integer written there: not a float
    b = Builder(None, "ps")
    b.insns = prog
    assert b.flow_handle(prog[2], 5) is None


def test_an_instruction_that_may_write_the_register_without_surely_doing_so_gives_up():
    # an op the translator does not know writes "R4 to R7" as far as gpr_dests can tell: R5 is "maybe" written
    prog = [mov_c(0x00, 5, 3, 0x10), Insn(0x10, "XYZ", "xyz_", Rd=4), tex(0x20, 5)]
    assert key_of(prog) is None


def test_a_load_writes_as_many_registers_as_its_size_says():
    ldg = Insn(0x10, "LDG", "ldg_x", Rd=4, Ra=2, Ra_offset=0)
    ldg.f["sz"] = Item(0, ["32"])
    assert key_of([mov_c(0x00, 5, 3, 0x10), ldg, tex(0x20, 5)]) == (3, 4)   # R4 only: R5 still holds the handle
    wide = Insn(0x10, "LDG", "ldg_x", Rd=4, Ra=2, Ra_offset=0)
    wide.f["sz"] = Item(0, ["64"])
    assert key_of([mov_c(0x00, 5, 3, 0x10), wide, tex(0x20, 5)]) is None   # R4 and R5: an integer now in R5

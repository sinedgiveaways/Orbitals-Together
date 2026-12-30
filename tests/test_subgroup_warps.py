"""Warps of 32 in any subgroup size (sm86/translate/glsl/common.py SG32_FN, thread.py): the warp operations a
translated shader uses (ballots, lane masks, votes, MATCH, SHFL, REDUX, LDSM, MOVM, HMMA) read only their own warp
of 32 lanes, so a GPU that runs a stage in waves of 64 runs each wave as two warps.

Why: the RX 580 (GCN) runs every stage at 64 lanes and its driver pins 32 on none ("subgroup size 64 ... size control 1
(64-64, required stages 0x20)", issue #244's log of 29/12/2026). subgroupBallot(p).x gave lanes 32-63 the other half's
bits and subgroupShuffle(v, s & 31u) read it, and that GPU drew no world. No game data: the instructions are made up,
with the fields the translator reads. The whole shaders go through glslc and spirv-val when they are on PATH (or in
$GLSLC_DIR), as the setup builds them.

Usage: uv run pytest tests/test_subgroup_warps.py
"""

import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sm86/translate"))
from glsl.common import SG32_FN  # noqa: E402
from glsl.core import Builder  # noqa: E402
from glsl.head import declarations  # noqa: E402

RZ, PT = 255, 7


class Item:
    def __init__(self, value: int = 0, symbols: list[str] | None = None) -> None:
        self.value, self.symbols, self.slot_values = value, symbols or [], []


class Insn:
    """An instruction as the translator reads it: op, class, fields (Insn of sm86/translate/program.py)."""

    def __init__(self, op: str, sym: dict | None = None, **v) -> None:
        self.op, self.cls, self.pc = op, "x", 0
        self.f = {k.replace("_at_", "@"): Item(x) for k, x in v.items()}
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


def warp_ops(b: Builder) -> list[str]:
    """One of each warp operation, into r1..r20 and p1..p3."""
    return [
        b.vote(Insn("VOTE", sym={"voteop": "ALL"}, Pp=0, Pp_at_not=0, Rd=1, Pu=1)),
        b.vote(Insn("VOTE", sym={"voteop": "ANY"}, Pp=0, Pp_at_not=0, Rd=RZ, Pu=2)),
        b.vote(Insn("VOTE", sym={"voteop": "EQ"}, Pp=0, Pp_at_not=0, Rd=RZ, Pu=3)),
        b.match(Insn("MATCH", sym={"op": "ALL", "sz": "U32"}, Ra=2, Rd=3, Pu=PT)),
        b.match(Insn("MATCH", sym={"op": "ANY", "sz": "U64"}, Ra=4, Rd=6)),
        b.shfl(Insn("SHFL", sym={"shflmd": "BFLY"}, Ra=7, Rb=8, Rc=9, Rd=10, Pu=PT)),
        b.redux(Insn("REDUX", sym={"op": "SUM", "sz": "U32"}, Ra=11, Rd=12)),
        b.redux(Insn("REDUX", sym={"op": "MIN", "sz": "S32"}, Ra=11, Rd=13)),
        b.s2r(Insn("S2R", sym={"SRa": "SR_LANEID"}, Rd=14)),
        b.s2r(Insn("S2R", sym={"SRa": "SR_LTMASK"}, Rd=15)),
        b.s2r(Insn("S2R", sym={"SRa": "SR_EQMASK"}, Rd=16)),
    ]


def shader(stage: str) -> str:
    b = Builder(None, stage)
    body = warp_ops(b)
    head = declarations(b, stage, (64, 1, 1, 0) if stage == "cs" else None)
    regs = ", ".join(f"r{n} = 0u" for n in range(1, 21))
    out = (
        ["layout(set = 0, binding = 0) buffer O { uint o[]; };"]
        if stage == "cs"
        else ["layout(location = 0) out uvec4 o_col;"]
    )
    store = (
        "o[gl_GlobalInvocationID.x] = r1 ^ r3 ^ r6 ^ r10 ^ r12 ^ r13 ^ r14 ^ r15 ^ r16 ^ uint(p1) ^ uint(p2) ^ uint(p3);"
        if stage == "cs"
        else "o_col = uvec4(r1 ^ r3 ^ r6 ^ r10, r12 ^ r13, r14 ^ r15 ^ r16, uint(p1) ^ uint(p2) ^ uint(p3));"
    )
    main = ["void main() {", f"    uint {regs};", "    bool p0 = gl_SubgroupSize > 7u, p1, p2, p3;", *body, store, "}"]
    return "\n".join([*head, *out, *main])


def test_ballots_and_lane_masks_take_the_warps_word() -> None:
    b = Builder(None, "cs")
    code = " ".join(warp_ops(b))
    assert "r1 = sg_ballot(p0);" in code
    assert "r14 = SG_LANE;" in code and "r15 = sg_word(gl_SubgroupLtMask);" in code
    # nothing reads the first 32 lanes' word or a lane past the warp directly any more
    assert ".x;" not in code and "gl_SubgroupInvocationID" not in code
    assert re.search(r"subgroupShuffle\(mv, SG_SRC\(", code)


def test_votes_and_reductions_count_the_warps_lanes() -> None:
    b = Builder(None, "cs")
    code = " ".join(warp_ops(b))
    assert "p1 = sg_all(p0);" in code and "p2 = sg_any(p0);" in code and "p3 = sg_alleq(p0);" in code
    assert "r12 = sg_sum_u(r11);" in code and "r13 = uint(sg_min_i(int(r11)));" in code
    head = "\n".join(declarations(b, "cs", (64, 1, 1, 0)))
    assert SG32_FN in head
    # one reduction per warp of the wave, the others giving the identity; the plain one at 32 lanes
    assert "uint sg_sum_u(uint v) { if (gl_SubgroupSize <= 32u) return subgroupAdd(v);" in head
    assert "subgroupMin(SG_WARP == w ? v : int(0x7fffffffu))" in head


def test_the_helpers_read_only_their_warp() -> None:
    assert "#define SG_SRC(s) ((gl_SubgroupInvocationID & ~31u) | ((s) & 31u))" in SG32_FN
    assert "w == 0u ? b.x : w == 1u ? b.y : w == 2u ? b.z : b.w" in SG32_FN
    # at 32 lanes the plain votes, as before
    assert "gl_SubgroupSize <= 32u ? subgroupAll(p)" in SG32_FN


def tool(name: str) -> str | None:
    d = os.environ.get("GLSLC_DIR")
    if d and (Path(d) / name).is_file():
        return str(Path(d) / name)
    return shutil.which(name)


@pytest.mark.parametrize("stage", ["cs", "ps"])
def test_the_shaders_compile_and_validate(stage: str, tmp_path: Path) -> None:
    glslc, val = tool("glslc"), tool("spirv-val")
    if not glslc or not val:
        pytest.skip("needs glslc and spirv-val (GLSLC_DIR or PATH)")
    src = tmp_path / f"t.{'comp' if stage == 'cs' else 'frag'}"
    src.write_text(shader(stage), encoding="utf-8")
    spv = tmp_path / "t.spv"
    r = subprocess.run([glslc, "--target-env=vulkan1.3", str(src), "-o", str(spv)], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr + "\n" + src.read_text()
    v = subprocess.run([val, "--target-env", "vulkan1.3", str(spv)], capture_output=True, text=True)
    assert v.returncode == 0, v.stderr

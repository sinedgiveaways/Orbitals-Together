"""The switch form as one function per straight segment (glsl/core.py switch_states).

Why: on AMD (amdllpc, RADV) the loop + switch with every register live across every case builds a phi web the
compiler drowns in -- program d5a7447d (cs) reached 716 OpPhis for 59 registers and its pipeline took minutes to
compile or hung (issue #36's 2791 skinning programs rebuilt as switches in 0.6.13, #25). As functions a segment's
registers live only in it. The rewrite must not change what runs: these tests execute both forms of made-up programs
(the exact line shapes core.py emits) under the same predicates and registers and compare the instruction traces and
the dispatch counts -- one loop iteration per jump, as the switch spent, so LOOP_CAP still bounds the same jumps.
"""

import itertools
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sm86/translate"))
from glsl.core import RETURN_END, switch_states  # noqa: E402

END = f"return {RETURN_END}u;"
CAP = 64   # a runaway program stops there in both forms: the traces must still agree


def rw(ln: str) -> str:
    """The rewrite switch_states applies to a jump line."""
    ln = re.sub(r"\{ pc = (.+?); continue; \}", r"return \1;", ln)
    return ln.replace("return;", END)


def body(*groups: tuple[int, list[str]]) -> list[str]:
    """The switch form's body as core.py emits it: a case label, then each instruction at 8 spaces."""
    return [ln for pc, lines in groups for ln in (f"    case {pc}u:", *(f"        {x}" for x in lines))]


def groups_of(body_lines: list[str]) -> dict[int, list[str]]:
    groups: dict[int, list[str]] = {}
    for ln in body_lines:
        m = re.match(r"    case (\d+)u:$", ln)
        if m:
            cur = int(m.group(1))
            groups[cur] = []
        else:
            groups[cur].append(ln[8:])
    return groups


def guard(c: str, preds: dict[str, bool]) -> bool:
    return all(preds[a.lstrip("!").strip("() ")] ^ a.startswith("!") for a in c.split(" && "))


def ret(ln: str, regs: dict[str, int]) -> int | None:
    m = re.fullmatch(r"return (.+);", ln)
    if not m:
        return None
    v = 0
    for t in m.group(1).split(" + "):
        v += int(t[:-1], 0) if t.endswith("u") else regs[t]
    return v


def run(space: list[str], where: dict[int, int], preds: dict[str, bool], regs: dict[str, int]) -> tuple[list, int]:
    """Both forms run here: `space` is the lines in execution order, `where` a case's position in it. An instruction
    appends itself to the trace; `return E;` dispatches to case E (E of RETURN_END ends the program); a guard skips to
    the next line. `jump` counts dispatches: one per taken jump, the loop iterations LOOP_CAP bounds."""
    pos, trace, jumps = where[0], [], 0
    while True:
        jumps += 1
        while pos < len(space):
            ln = space[pos]
            pos += 1
            m = re.fullmatch(r"if \((.+)\) \{ (.+) \}", ln)
            if m:
                if not guard(m.group(1), preds):
                    continue
                ln = m.group(2)
            r = ret(ln, regs)
            if r is None:
                trace.append(ln)   # an instruction
                continue
            if r == RETURN_END:
                return trace, jumps
            pos = where[r]
            break
        else:
            raise RuntimeError("ran off the lines")
        if jumps > CAP:
            return trace, jumps


def run_old(body_lines: list[str], preds: dict[str, bool], regs: dict[str, int]) -> tuple[list, int]:
    groups = groups_of(body_lines)
    flat: list[str] = []
    where: dict[int, int] = {}
    for pc in sorted(groups):
        where[pc] = len(flat)
        flat += [rw(ln) for ln in groups[pc]]
    return run(flat, where, preds, regs)


def run_new(body_lines: list[str], preds: dict[str, bool], regs: dict[str, int]) -> tuple[list, int]:
    fns, cases = switch_states(body_lines)
    bodies: dict[str, list[str]] = {}
    cur = None
    for ln in fns:
        m = re.match(r"uint st_(\d+)\(\) \{$", ln)
        if m:
            cur = f"st_{m.group(1)}"
            bodies[cur] = []
        elif ln == "}":
            cur = None
        else:
            bodies[cur].append(ln[4:] if ln.startswith("    ") else ln)
    dispatch: dict[int, str] = {}
    for ln in cases:
        m = re.match(r"    case (\d+)u: pc = st_(\d+)\(\); continue;$", ln)
        dispatch[int(m.group(1))] = f"st_{m.group(2)}"
    sizes = {pc: len(g) for pc, g in groups_of(body_lines).items()}
    pcs = sorted(sizes)
    where: dict[int, int] = {}
    entry = None
    for pc in pcs:   # a merged case runs from its lines inside the segment's function
        if dispatch[pc] == f"st_{pc}":
            entry = pc
        where[pc] = sum(size for q, size in sizes.items() if entry <= q < pc)
    space: list[str] = []
    starts: dict[int, int] = {}
    for pc in pcs:
        if dispatch[pc] == f"st_{pc}":
            starts[f"st_{pc}"] = len(space)
            space += bodies[f"st_{pc}"]
    return run(space, {pc: starts[dispatch[pc]] + off for pc, off in where.items()}, preds, regs)


def both_forms(body_lines: list[str], pred_names: list[str], regs_list: list[dict[str, int]]) -> None:
    for bits in itertools.product([False, True], repeat=len(pred_names)):
        preds = dict(zip(pred_names, bits))
        for regs in regs_list:
            t1, j1 = run_old(body_lines, preds, regs)
            t2, j2 = run_new(body_lines, preds, regs)
            assert t1 == t2, f"{preds} {regs}: {t1} != {t2}"
            assert j1 == j2, f"{preds} {regs}: {j1} dispatches != {j2}"


def test_straight_code_merges_into_one_function():
    lines = body((0, ["x0;", "x1;"]), (32, ["x2;", "return;"]))
    fns, cases = switch_states(lines)
    assert fns == ["uint st_0() {", "    x0;", "    x1;", "    x2;", f"    {END}", "}"]
    assert cases == ["    case 0u: pc = st_0(); continue;", "    case 32u: pc = st_0(); continue;"]
    both_forms(lines, [], [{}])


def test_guarded_jump_keeps_its_fall_through():
    lines = body((0, ["x0;", "if (p0) { { pc = 64u; continue; } }"]), (32, ["x1;", "{ pc = 96u; continue; }"]),
                 (64, ["x2;", "return;"]), (96, ["return;"]))
    both_forms(lines, ["p0"], [{}])


def test_exit_and_bare_return_end_the_program():
    lines = body((0, ["x0;", "if (p0) { return; }"]), (32, ["x1;", "return;"]))
    both_forms(lines, ["p0"], [{}])
    lines = body((0, ["x0;", "return;"]))   # a BRA to itself: the closing loop after the last EXIT
    both_forms(lines, [], [{}])


def test_a_computed_ret_jumps_where_the_register_says():
    lines = body((0, ["x0;", "{ pc = r6 + 32u; continue; }"]), (32, ["x1;", "return;"]), (64, ["return;"]))
    both_forms(lines, [], [{"r6": 0}, {"r6": 32}])


def test_a_back_jump_runs_the_same_states_again():
    lines = body((0, ["x0;", "if (p0) { { pc = 0u; continue; } }"]), (32, ["return;"]))
    for p0 in (False, True):   # true: both forms hit the cap with the same trace
        t1, j1 = run_old(lines, {"p0": p0}, {})
        t2, j2 = run_new(lines, {"p0": p0}, {})
        assert t1 == t2 and j1 == j2


def test_an_empty_case_falls_into_the_next():
    lines = body((0, ["x0;", "{ pc = 96u; continue; }"]), (32, []), (64, ["x1;"]), (96, ["return;"]))
    both_forms(lines, [], [{}])


def test_a_case_without_a_return_returns_to_the_default():
    # a program that runs off its last instruction spins to LOOP_CAP in the switch (the pc never changes); as a
    # function it ends instead: the one divergence, unreachable for real programs (every one ends in EXIT or a BRA,
    # and trailing padding emits nothing), pinned here
    lines = body((0, ["x0;"]))
    fns, _ = switch_states(lines)
    assert fns == ["uint st_0() {", "    x0;", f"    {END}", "}"]
    assert run_new(lines, {}, {}) == (["x0;"], 1)
    with pytest.raises(RuntimeError):
        run_old(lines, {}, {})


def test_an_unexpected_body_is_refused():
    assert switch_states(["junk"]) is None
    assert switch_states(body((0, ["x0;"]))[:1] + ["    loose"] + body((0, ["x0;"]))[1:]) is None

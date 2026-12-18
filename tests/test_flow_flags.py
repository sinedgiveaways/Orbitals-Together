"""sm86/translate/flow_flags.py: the flag-per-block form for branches flow.py cannot nest, checked with flow_sim against
the branch graph, and what it refuses."""

import random
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sm86/translate"))
import flow  # noqa: E402
import flow_flags  # noqa: E402
import flow_sim  # noqa: E402


def program(n: int, branches: dict) -> list[str]:
    """n instructions, each a statement except the branches."""
    return ["" if k in branches else f"x{k};" for k in range(n)]


def same(stmts: list[str], branches: dict, seeds: int = 64) -> bool:
    """The flag lines and their block-index form (flow_flags.to_index) both run as the branch graph does."""
    mk, nb = flow_sim.markers(stmts), flow_sim.named(branches)
    lines = flow_flags.structure(mk, nb)
    return (
        flow_sim.diff(mk, nb, lines, seeds) is None and flow_sim.diff(mk, nb, flow_flags.to_index(lines), seeds) is None
    )


def test_branches_that_cross():
    # two conditional jumps whose ranges overlap (1 -> 3 over 2, 2 -> 4 over 3) and a third from inside the second: no
    # nesting expresses them and flow.py's tail copies do not apply, so the program kept the switch (the shape behind
    # FS 9442790a's and CS a9e4fdb1's, issue #25, 08/12/2026); the flags follow it.
    branches = {1: (3, "p1"), 2: (4, "p2"), 3: (6, "p3")}
    stmts = program(6, branches)
    used = []
    real = flow_flags.structure
    try:
        flow_flags.structure = lambda s, b: used.append(1) or real(s, b)
        lines = flow.structure(stmts, branches)
    finally:
        flow_flags.structure = real
    assert used and any(x.strip() == "fcur = 3u;" for x in lines)  # what the translator emits: one block index
    assert not any("fb[" in x or "g3" in x for x in lines)
    assert same(stmts, branches)


def test_loop_with_a_continue_a_break_and_a_nested_loop():
    # 2-20 a loop (back edge at 20); 5-9 a loop inside it; 7 continues the outer loop, 12 leaves it to 25, 14 jumps
    # forward inside it
    branches = {20: (2, "p20"), 9: (5, "p9"), 7: (2, "p7"), 12: (25, "p12"), 14: (18, "p14")}
    assert same(program(27, branches), branches)


def test_refused_shapes():
    # loops that overlap without nesting
    with pytest.raises(flow.Fail):
        flow_flags.structure(program(12, {8: (2, "a"), 10: (5, "b")}), {8: (2, "a"), 10: (5, "b")})
    # a jump into a loop's body, not at its head
    branches = {0: (6, "a"), 9: (4, "b")}
    with pytest.raises(flow.Fail):
        flow_flags.structure(program(12, branches), branches)


def test_random_graphs():
    # whatever the form accepts runs as the branch graph does (predicated EXITs included)
    rng = random.Random(7)
    accepted = 0
    for _ in range(400):
        n = rng.randint(5, 50)
        branches = {}
        for k in range(n):
            r = rng.random()
            if r < 0.15:
                branches[k] = (rng.randint(k + 1, n), f"p{k}")
            elif r < 0.2:
                branches[k] = (rng.randint(k + 1, n), None)
            elif r < 0.24 and k:
                branches[k] = (rng.randint(max(0, k - 10), k), f"q{k}")
        stmts = ["" if k in branches else (f"if (e{k}) {{ return; }}" if rng.random() < 0.03 else f"x{k};")
                 for k in range(n)]  # fmt: skip
        try:
            assert same(stmts, branches, 16)
            accepted += 1
        except flow.Fail:
            pass
    assert accepted > 200


def test_index_form_follows_the_flags():
    # exactly one flag is set at any time, so the block index runs the same instructions as the flags, also where the
    # flag form itself differs from the branch graph (flow.structure refuses those)
    rng = random.Random(11)
    checked = 0
    for _ in range(200):
        n = rng.randint(4, 30)
        branches = {}
        for k in range(n):
            if rng.random() < 0.25:
                t = rng.randint(0, n) if rng.random() < 0.8 else rng.randint(max(0, k - 6), k)
                branches[k] = (t, None if rng.random() < 0.3 else f"c{k}")
        stmts = ["" if k in branches else (f"if (e{k}) return;" if rng.random() < 0.05 else f"x{k};") for k in range(n)]
        mk = flow_sim.markers(stmts)
        try:
            lines = flow_flags.structure(mk, flow_sim.named(branches))
        except flow.Fail:
            continue
        a, b = flow_sim.parse(lines), flow_sim.parse(flow_flags.to_index(lines))
        for seed in range(8):
            assert flow_sim.run_structured(a, seed) == flow_sim.run_structured(b, seed)
        checked += 1
    assert checked > 50

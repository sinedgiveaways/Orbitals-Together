"""Structured control flow for the programs flow.py cannot nest: each basic block under a flag that the jump into it sets.

Why: flow._structure needs every forward jump to land at the end of its own if / else (or of a range a flag guards);
ptxas leaves jumps from a then-part into the middle of an else-part (merged tails of if / else chains) that no nesting
expresses, and those programs fell back to the switch (pc) state machine: one loop around every instruction, with all
registers carried from pass to pass. On an RX 6650 XT two such programs cost ~70 ms each time they ran (FS 9442790a…,
whose then-part at 80 jumps into the else-part at 84, and CS a9e4fdb1…; Samro2364 in issue #25, 08/12/2026: the title
screen at 6.4 fps, 12 with the FS's draw left out), where the owner's RTX 4080 draws the whole title in 1-2 ms; AMD's
compiler also took 2-6 s on 21 switch-form programs (flow.py _dup_tails). Here only the program's own loops are loops.

The form: one flag per block, true while control is on its way there. The flags are the elements of one local bool
array, each block's flag a #define of its element: a flag per scalar variable made glslang's SPIR-V explode under
spirv-opt -O, whose ssa-rewrite puts a phi for every variable live across a join at it, and a big program's 1 400+
flags x its 10 000 joins passed the 4 194 303 ids of the SPIR-V bound (12 census programs: 4 crashed shaderc inside
shaderc_compile_into_spv -- the setup's access violation, issue #25, 10/12/2026 -- and 8 gave 'ID overflow'; the same
GLSL with the flags in an array compiles in 16 s to a module a third smaller than the switch's). A block runs under
`if (its flag)`, clears it,
runs its instructions and sets the flag of the block it goes to (the branch's target or the next block). Blocks are in
program order and every jump that is not a loop's back edge goes forward, so one pass over them in order follows the
program. A loop (the instructions from a back edge's target to the last back edge to it) is
`if (head) do { ...blocks... } while (head)`: a back edge or a continue sets the head's flag again; a jump out sets a
flag past the loop, so nothing more inside runs and the loop ends. Exactly one flag is set at any time. Fail (the
switch stays) for loops that overlap without nesting and for a jump into a loop other than at its head.

flow.structure checks the result with flow_sim like its own, on the lines it parses: `if (!(!(gK))) {` for a block's
guard, `if (!(cond)) { ... } else { ... }` for a branch, `gK = true;` and `gK = false;`; then on what the translator
emits, the same lines with the flags as one block index (to_index).
"""

import re

from flow import Fail


def structure(stmts: list[str], branches: dict[int, tuple[int, str | None]]) -> list[str]:
    """Lines of main's body, as flow._structure returns them. stmts[k]: GLSL of instruction k ('' for none);
    branches[k] = (target index, condition or None when unconditional), a target past the end meaning the end."""
    n = len(stmts)
    loops: dict[int, int] = {}  # head -> last back edge
    for k, (t, _) in branches.items():
        if t <= k:
            loops[t] = max(loops.get(t, k), k)
    spans = sorted(loops.items())
    for a, (h1, e1) in enumerate(spans):  # nested or apart
        for h2, e2 in spans[a + 1 :]:
            if h2 <= e1 < e2:
                raise Fail

    def loops_of(k: int) -> list[tuple[int, int]]:
        return [(h, e) for h, e in spans if h <= k <= e]

    for k, (t, _) in branches.items():
        if t >= n:
            continue
        inside = set(loops_of(k))
        if t <= k:  # back: to the head of a loop around k
            if t not in loops or (t, loops[t]) not in inside:
                raise Fail
        else:  # forward: into no loop that k is outside of, except at its head
            for h, e in loops_of(t):
                if (h, e) not in inside and t != h:
                    raise Fail

    leaders = {0} | set(loops) | {e + 1 for e in loops.values()}
    leaders |= {t for t, _ in branches.values() if t < n} | {k + 1 for k in branches}
    leaders = sorted(x for x in leaders if x < n)
    nxt = {x: (leaders[i + 1] if i + 1 < len(leaders) else n) for i, x in enumerate(leaders)}

    def go(t: int) -> list[str]:
        return [f"        g{t} = true;"] if t < n else []  # the end: no flag, nothing more runs

    # the flags live in one array behind a #define each: lines keep the gK form flow_sim parses, while the elements
    # stay in memory, where ssa-rewrite leaves them alone (a scalar per flag passed the SPIR-V id bound, see above)
    out = [f"    bool fb[{n}];", f"    for (int i = 0; i < {n}; i++) fb[i] = false;"]
    out += [f"    #define g{x} fb[{x}]" for x in leaders]
    out.append("        g0 = true;")

    def emit(lo: int, hi: int) -> None:
        """The blocks of [lo, hi); a loop whose head is in it is one item."""
        x = lo
        while x < hi:
            if x in loops and not (x == lo and hi == loops[x] + 1 and inner_loop.get(lo)):
                e = loops[x]
                out.append(f"    if (!(!(g{x}))) {{")
                out.append("    do {")
                inner_loop[x] = True
                emit(x, e + 1)
                out.append(f"    }} while ((g{x}) && ++loops < LOOP_CAP);")
                out.append("    }")
                x = e + 1
                continue
            end = nxt[x]
            out.append(f"    if (!(!(g{x}))) {{")
            out.append(f"        g{x} = false;")
            for k in range(x, end):
                if stmts[k]:
                    out.append(f"        {stmts[k]}")
            last = end - 1
            if last in branches:
                t, c = branches[last]
                if c is None:
                    out.extend(go(t))
                else:
                    out.append(f"    if (!({c})) {{")
                    out.extend(go(last + 1))
                    out.append("    } else {")
                    out.extend(go(t))
                    out.append("    }")
            else:
                out.extend(go(end))
            out.append("    }")
            x = end

    inner_loop: dict[int, bool] = {}
    emit(0, n)
    return out


# The GLSL the translator emits: the flags as one block index. Exactly one flag is set at any time (above), so
# `fcur == K` says what gK says: a block's guard and a loop's test compare it, `gK = true;` stores K, `gK = false;` stores
# no block (~0u, the end). With a bool per block, glslang and spirv-opt -O turn the flags into SSA booleans, a phi for
# every flag live across each join: 34 to 255 boolean phis in the nine pixel programs of this form seen in play, at most
# 16 in the others. The RTX 50 driver runs exactly those nine 11 to 48 times slower than an RTX 4080 does, while the
# other programs run as fast or faster (issue #133, RTX 5070 Ti 621.47 against RTX 4080 616.92, ORBITALS_PASS_TIMING=draw,
# 16/12/2026: 93b54007 74.8 ms a frame against 2.0, d64e1b92 29.7 against 0.8, the menu at 22 fps). One index is one
# variable, one phi per join. flow_sim parses this form too, and flow.structure checks it as well as the flag lines.
_GUARD = re.compile(r"(\s*)if \(!\(!\(g(\d+)\)\)\) \{")
_LOOP_END = re.compile(r"(\s*)\} while \(\(g(\d+)\) && \+\+loops < LOOP_CAP\);")
_SET = re.compile(r"(\s*)g(\d+) = (true|false);")


def to_index(lines: list[str]) -> list[str]:
    """structure's lines with the flags as one uint block index, fcur."""
    out = []
    for line in lines:
        s = line.strip()
        if s.startswith("bool fb["):
            out.append("    uint fcur = ~0u;")
        elif s.startswith("for (int i = 0; i <") or s.startswith("#define g"):
            continue
        elif m := _GUARD.fullmatch(line):
            out.append(f"{m[1]}if (!(!(fcur == {m[2]}u))) {{")
        elif m := _LOOP_END.fullmatch(line):
            out.append(f"{m[1]}}} while ((fcur == {m[2]}u) && ++loops < LOOP_CAP);")
        elif m := _SET.fullmatch(line):
            out.append(f"{m[1]}fcur = {m[2] + 'u' if m[3] == 'true' else '~0u'};")
        else:
            out.append(line)
    return out

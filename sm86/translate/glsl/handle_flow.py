"""Texture handle by reaching definitions: the handle register of a TEX, found through the program's branches.

Why: the linear trace (mem.py track_handle, tex.py handle_alternatives) follows the registers in program order, so a
handle written on one branch and a float written on another that comes later in the listing reads as "lanes hold FFMA,
no handle", though the TEX is reached with the handle or with the float and nothing else. Here the definitions that
reach the TEX are collected through the control-flow graph, backwards from it: each is a constant-bank handle (a MOV of
c[b][x], a copy of one, or the OR of two such words, `MOV R, c; LOP3 R |= c`), or a float result (tex.py's junk: the
lanes that hold one sample with a meaningless handle and cannot use the result, the same rule handle_alternatives
applies to the lanes no write covers). When every reaching definition is one of those and the handles are one texture,
that is the key. Anything else (a zero or immediate, an integer computed, a load, no write on a path, a program with a
computed jump) is not decided here: the caller refuses as before. A CALL goes to its target and a RET to the instruction
after every CALL (ptxas keeps one short helper after the last EXIT and calls it from several places, the return address
a constant: glsl/subroutines.py): more paths than the program runs, which can only add definitions, never hide one.

Prototype on Orbitals' dump (07/12/2026, scratch): 3 of the 42 refused programs end with one texture and floats.
"""

from program import Insn

from glsl.common import RZ

DEPTH = 8   # copies followed
STEPS = 200000   # instructions visited in one search: a bound for the 80 000-instruction programs

LOADS = {"LDG", "LDL", "LDS", "LDC", "LD", "ALD", "ULDC", "LDGSTS"}   # one destination register per 32 bits of sz

BRANCHY = {"BRX", "BRXU", "JMX", "JMXU", "JMP"}   # computed jumps: the graph is not known


class HandleFlow:
    """Mixin of Builder (core.py): flow_handle, with `insns` set by translate()."""

    insns: list[Insn]

    def _cfg(self) -> tuple[dict[int, int], list[list[int]]] | None:
        """(pc -> index, predecessors of each instruction), None when the graph is not known (a computed jump or a RET)."""
        if getattr(self, "_flow_done", False):
            return (self._flow_index, self._flow_preds) if self._flow_preds is not None else None
        self._flow_done, self._flow_preds, self._flow_index = True, None, {}
        insns = getattr(self, "insns", None)
        if not insns or any(j.op in BRANCHY for j in insns):
            return None
        index = {j.pc: k for k, j in enumerate(insns)}
        preds: list[list[int]] = [[] for _ in insns]
        n = len(insns)
        returns = [k + 1 for k, j in enumerate(insns) if j.op == "CALL" and k + 1 < n]
        for k, j in enumerate(insns):
            guarded = j.v("Pg", 7) != 7 or bool(j.v("Pg@not", 0)) or j.v("UPg", 7) != 7
            succ = []
            if j.op == "BRA":
                t = index.get(j.pc + 16 + 4 * j.sv("sImm"))
                pp = j.v("Pp", 7) != 7 or bool(j.v("Pp@not", 0))
                if t is not None:
                    succ.append(t)
                if (guarded or pp) and k + 1 < n:
                    succ.append(k + 1)
            elif j.op == "CALL":
                t = index.get(j.pc + 16 + 4 * j.sv("Sa"))
                if t is not None:
                    succ.append(t)
                if guarded and k + 1 < n:
                    succ.append(k + 1)
            elif j.op == "RET":
                succ.extend(returns)
                if guarded and k + 1 < n:
                    succ.append(k + 1)
            elif j.op == "EXIT":
                if guarded and k + 1 < n:
                    succ.append(k + 1)
            elif k + 1 < n:
                succ.append(k + 1)
            for t in succ:
                preds[t].append(k)
        self._flow_index, self._flow_preds = index, preds
        return index, preds

    def _writes(self, j: Insn, r: int) -> int:
        """0: j does not write register r, 1: it surely does, 2: it may (Builder.gpr_dests is generous with the ops it
        does not know: Rd to Rd + 3). A load writes Rd and as many registers as its size says."""
        if r not in self.gpr_dests(j):
            return 0
        if r in self.gpr_dests(j, exact=True):
            return 1
        if j.op in LOADS and j.has("Rd") and j.v("Rd") != RZ:
            n = {"64": 2, "128": 4}.get(j.sym("sz"), 1)
            return 1 if j.v("Rd") <= r < j.v("Rd") + n else 0
        return 2

    def _defs(self, k: int, r: int) -> list[int] | None:
        """Indexes of the definitions of register r that reach insns[k] (an unguarded one ends its path, a guarded one
        does not); None when some path reaches the program's start without one, or one instruction may write r without
        surely doing so, or the search is too long."""
        cfg = self._cfg()
        if cfg is None:
            return None
        _, preds = cfg
        insns = self.insns
        seen, found, todo, steps = set(), [], list(preds[k]), 0
        while todo:
            q = todo.pop()
            if q in seen:
                continue
            seen.add(q)
            steps += 1
            if steps > STEPS:
                return None
            j = insns[q]
            w = self._writes(j, r)
            if w == 2:
                return None
            if w:
                found.append(q)
                if j.v("Pg", 7) == 7 and not j.v("Pg@not", 0) and j.v("UPg", 7) == 7:
                    continue
            if not preds[q]:
                return None   # the program's start: the register was never written on this path
            todo.extend(preds[q])
        return found

    def _value(self, q: int, depth: int = 0) -> set | None:
        """What insns[q] leaves in its destination: {("k", (bank, byte))}, {("o", pair)}, {"junk"}, or a union of those
        through copies; None for anything else."""
        j = self.insns[q]
        if depth > DEPTH:
            return None
        mov_const = j.op == "MOV" or (j.op == "IMAD" and j.v("Ra", 0) == RZ and j.v("Rb", 0) == RZ and "RRC" in j.cls)
        konst = self.const_operand(j) if mov_const else None
        if konst is not None:
            return {("k", konst)}
        if self.op_name(j) in self.JUNK_OPS:
            return {"junk"}
        src = None
        if j.op == "MOV" and j.has("Rb") and j.v("Rb") != RZ and not j.has("URb"):
            src = j.v("Rb")
        elif (j.op == "IMAD" and j.cls.split("__")[0] == "imad" and j.has("Rc") and j.v("Rc") != RZ
              and j.v("Ra", 0) == RZ and j.v("Rb", 0) == RZ and j.sym("X") != "X" and not j.v("Rc@invert", 0)
              and not j.v("Rc@negate", 0)):  # fmt: skip
            src = j.v("Rc")
        if src is not None:
            return self._through(q, src, depth)
        if (j.op == "LOP3" and j.v("imm8", 0) & 0x55 == 0x54 and j.v("Rc", RZ) == RZ and j.has("Ra")
                and not j.v("Ra@not", 0) and not j.v("Rc@not", 0)):  # fmt: skip
            c = self.const_operand(j)
            if c is None:
                return None
            vals = self._through(q, j.v("Ra"), depth)
            if vals is None:
                return None
            out = set()
            for v in vals:
                if v == "junk":
                    out.add("junk")
                elif v[0] == "k":
                    out.add(("o", (v[1], c)))
                else:
                    return None
            return out
        return None

    def _through(self, q: int, r: int, depth: int) -> set | None:
        """The union of what the definitions of register r that reach insns[q] leave."""
        defs = self._defs(q, r)
        if not defs:
            return None
        out: set = set()
        for d in defs:
            v = self._value(d, depth + 1)
            if v is None:
                return None
            out |= v
        return out

    def flow_handle(self, i: Insn, h: int) -> tuple[int, int] | None:
        """The texture key of register h at the TEX i by the definitions that reach it, or None (not decided)."""
        if self._cfg() is None:
            return None
        k = self._flow_index.get(i.pc)
        if k is None:
            return None
        vals = self._through(k, h, 0)
        if not vals:
            return None
        real = {v for v in vals if v != "junk"}
        if len(real) != 1:   # no handle at all (floats only) or several textures: the guards would have to say which
            return None
        kind, val = next(iter(real))
        if kind == "k":
            return val[0], val[1] // 4
        return self.or_key(i, val)

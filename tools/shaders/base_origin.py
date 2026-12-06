"""Where the uniform base of the global accesses comes from, in the dumped programs the translator refuses with
"base not a traced storage buffer" (LDG/STG/ATOMG [Ra + URb]): for each such access, the instructions that last wrote
its base register before it, walked back a few steps, counted by shape (mnemonic, class and constant bank operands, no
other bits of the program). The counts say which origin glsl/mem.py global_addr should follow.

Why: 48 of the 65 programs a run of Orbitals could not translate (17/11/2026) fail there: their draws are skipped, and
the title screen, menu and character select lose their backgrounds. The programs are the player's (ORBITALS_SPIRV_DUMP)
and stay on their machine; only the counts are printed.

--all looks at every dumped program (a check of the tool); --keys k1,k2 details the texture handles of those
programs (each writer, each operand of an OR, jump targets in between); --tex counts instead where the texture handles of the
programs refused with "texture handle in a register not traced to a constant bank" come from.

Usage (Windows, from the folder that holds orbitals-together.exe and setup\\; forward slashes, as a "\\n" in a pasted
path breaks the line):
    setup\\python\\python.exe setup/src/tools/shaders/base_origin.py --dumped spirv-dump [--spec FILE] [--depth N]
--spec defaults to the installation's sm86/instructions.json (made by dumped_shaders.py).

The programs the setup could not translate (Orbitals' own, read from its IoStore containers) are not in a run's dump: write
them first with `setup/python/python.exe setup/src/tools/shaders/iostore.py programs romfs --exe orbitals-together.exe
--out <DIR>` (minutes; the folder holds the game's data: delete it after), then
    setup\\python\\python.exe setup/src/tools/shaders/base_origin.py --dumped <DIR> --tex --bare --failed spirv/failed-setup.tsv
--failed looks only at the programs that file lists (the setup's list of those it could not translate: a few minutes
instead of all 23 000 programs); --bare leaves the constant offsets out of the shapes, so that the one pattern of many
textures is one line; with --tex each shape also says how many writers of the handle register came since the last
unconditional one (the predicated MOV/LOP3 ladders) and whether a jump target lies between the last writer and the use.
--why (with the same --failed) goes further: it wraps two methods of the translator for the run and prints, for each refused
program, one line saying which register held the handle (Rb, Rb+1...), how its last write went through the tracking and
which condition it missed, with three example program keys for `--keys`.
"""

import argparse
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "sm86/translate"))
sys.path.insert(0, str(ROOT / "tools/shaders"))

import glsl  # noqa: E402
from glsl.core import Builder  # noqa: E402  (--why wraps two of its methods)
from glsl.tex import TexOps  # noqa: E402  (DIMS: the sources of a texture instruction)
from extract import sph_stage, trim  # noqa: E402
from program import Decoder  # noqa: E402

RZ, URZ = 255, 63
BASES = ("Ra_URb", "Ra_URc")


BARE = False   # --bare: constant operands as their bank only
PT = 7
WHY: list[str] = []   # --why: what tex_key found for the program being translated, one line a refusal


def _guard_of(i) -> tuple[int, int] | None:
    g, neg = i.v("Pg", PT), i.v("Pg@not", 0)
    return None if g == PT and not neg else (g, neg)


def why_install() -> None:
    """--why: ask the translator itself why a texture handle was not traced, instead of guessing from the program. Two of
    its methods are wrapped for this process only: track_ssbo (it calls track_handle and the uniform-register tracking)
    keeps, for each register an instruction writes, what that write needed and found; tex_key, when it refuses, says which
    of those conditions failed for the handle's last write. Nothing of the translator changes."""
    track, key = Builder.track_ssbo, Builder.tex_key

    def tracked(self, i):
        what = {}
        if i.has("URd") and i.v("URd") != URZ:
            a, b = (i.v(f, URZ) for f in ("URa", "URb"))
            what = {"kind": "u", "n": i.v("URd"), "a_const": a in self.ur_const, "b_const": b in self.ur_const,
                    "lut": i.v("imm8", 0), "uguard": i.v("UPg", PT) != PT or bool(i.v("UPg@not", 0)),
                    "a_or": a in self.ur_or or a in self.ur_const, "b_or": b in self.ur_or or b in self.ur_const}  # fmt: skip
        elif i.has("Rd") and i.v("Rd") != RZ and i.op != "STG":
            a = i.v("Ra", RZ)
            what = {"kind": "r", "n": i.v("Rd"), "a_tracked": a in self.r_const, "rc_zero": i.v("Rc", RZ) == RZ,
                    "lut": i.v("imm8", 0), "const": self.const_operand(i) is not None,
                    "negated": bool(i.v("Ra@not", 0) or i.v("Rc@not", 0))}  # fmt: skip
        track(self, i)
        if what:
            n = what["n"]
            what.update(op=i.op, cls=i.cls, guard=_guard_of(i) if what["kind"] == "r" else None,
                        after=n in (self.r_const if what["kind"] == "r" else self.ur_const)
                        or n in (self.r_or if what["kind"] == "r" else self.ur_or)
                        or n in self.ur_or_g)  # fmt: skip
            self.__dict__.setdefault("_why", {})[(what["kind"], n)] = what

    def keyed(self, i, hreg=None):
        try:
            return key(self, i, hreg)
        except glsl.Unsupported as e:
            if "texture handle in a register" in str(e):
                WHY.append(explain(self, i, hreg))
            raise

    Builder.track_ssbo, Builder.tex_key = tracked, keyed


def explain(b, i, hreg) -> str:
    """One line for a refused handle: the instruction class, which register holds the handle, how its last write went."""
    uni = next((f for f in ("URc", "URb") if "urc" in i.cls and i.has(f) and i.v(f) != URZ), None)
    if uni is not None:
        kind, n, where = "u", i.v(uni), uni
    else:
        h = hreg if hreg is not None else i.v("Rb", RZ)
        kind, n, where = "r", h, "Rb" if h == i.v("Rb", RZ) else f"Rb{h - i.v('Rb', RZ):+d}"
    use = _guard_of(i)
    head = f"{i.op} {i.cls}{' predicated' if use else ''}: handle in {where}"
    w = getattr(b, "_why", {}).get((kind, n))
    if w is None:
        return f"{head}: no write of it before (an input, or a write the translator did not see)"
    tail = f"last write {w['op']} {w['cls']}{' guarded' if w['guard'] else ''}"
    if w["after"]:
        entry = (b.r_const.get(n) or b.r_or.get(n)) if kind == "r" else None
        eg = entry[1] if entry else w["guard"]
        mism = kind == "r" and eg not in (None, use)
        return f"{head}: {tail}: traced" + (", but its guard is not the use's" if mism else ", a guarded entry the use does not imply")
    if kind == "u":
        if w["op"] == "ULOP3":
            bad = [k for k, ok in (("URa not from a ULDC", w["a_const"]), ("URb not from a ULDC", w["b_const"])) if not ok]
            if w["lut"] != 0xFC and not (w["lut"] & 0x55 == 0x54):
                bad.append("table is not a|b")
            return f"{head}: {tail}: not traced: {', '.join(bad) or 'guarded write'}"
        return f"{head}: {tail}: not traced (a {w['op']} the tracking does not follow)"
    if w["op"] == "LOP3":
        bad = [t for t, ok in (("table is not a|b", w["lut"] & 0x55 == 0x54), ("Rc is not RZ", w["rc_zero"]),
                               ("Ra not from a MOV of a constant", w["a_tracked"]), ("no constant operand", w["const"]),
                               ("an operand is negated", not w["negated"])) if not ok]  # fmt: skip
        return f"{head}: {tail}: not traced: {', '.join(bad) or 'unknown'}"
    return f"{head}: {tail}: not traced (a {w['op']} the tracking does not follow)"


def consts(i) -> str:
    """The instruction's constant bank operands, c[bank][offset]."""
    out = []
    for k, iv in i.f.items():
        if k.startswith("ConstBankAddress"):
            (_, bank), (slot, addr) = iv.slot_values
            out.append(f"c[{bank:#x}]" if BARE else f"c[{bank:#x}][{addr * 4 if slot.width == 14 else addr:#x}]")   # 14 bits: words; 16: bytes
    return " ".join(out)


def writes(i, kind: str, n: int) -> bool:
    """i writes register n ("u" uniform, "r" general), a pair's high half included."""
    f = "URd" if kind == "u" else "Rd"
    if not i.has(f) or (kind == "r" and i.op in ("STG", "STS", "STL", "ST")):
        return False
    d = i.v(f)
    wide = any(s in i.cls for s in ("64", "128")) or i.sym("sz") in ("64", "128")
    return d == n or (wide and d + 1 == n) or (i.sym("sz") == "128" and d < n <= d + 3)


def origin(insns: list, at: int, kind: str, n: int, depth: int) -> list[str]:
    """The shapes of the writes behind register n before insns[at], newest first."""
    chain = []
    for _ in range(depth):
        j = next((k for k in range(at - 1, -1, -1) if writes(insns[k], kind, n)), None)
        if j is None:
            chain.append(f"(no write of {'UR' if kind == 'u' else 'R'} before: an input)")
            break
        w = insns[j]
        extra = f" lut {w.v('imm8'):#x}" if w.has("imm8") else ""
        if w.has("Rc"):
            extra += " Rc=RZ" if w.v("Rc") == RZ else " Rc=R"
        if w.v("Pg", 7) != 7 or w.v("Pg@not", 0):
            extra += " predicated"
        if w.op in ("IMAD", "IADD3", "MOV", "LEA"):   # a copy or an offset: which operands are zero says which
            extra += "".join(f" {f}={'RZ' if w.v(f) == RZ else 'R'}" for f in ("Ra", "Rb") if w.has(f))
        chain.append(f"{w.op} {w.cls} {consts(w)}{extra}".strip())
        nxt = next(((("u", w.v(r)) for r in ("URa", "URb", "URc") if w.has(r) and w.v(r) != URZ)), None) or next(
            (("r", w.v(r)) for r in ("Ra", "Rb", "Rc") if w.has(r) and w.v(r) != RZ), None
        )
        if nxt is None:
            break
        (kind, n), at = nxt, j
    return chain


def writer(insns: list, at: int, kind: str, n: int) -> int | None:
    """The index of the last instruction before insns[at] that writes register n, or None."""
    return next((k for k in range(at - 1, -1, -1) if writes(insns[k], kind, n)), None)


JUMPS = ("BRA", "BRX", "JMP", "CALL", "BSSY", "BREAK", "SSY", "WARPSYNC", "BSYNC")


def handle_reg(i) -> int:
    """The register a TEX of a bindless class (_b_) reads its handle from, as glsl/tex.py tex() places it: the first source
    of the second group, after the coordinates; with .SCR the whole list (at most 4) goes 1 -> Ra; 2 -> Ra, Rb;
    3 -> Ra, Ra+1, Rb; 4 -> Ra, Ra+1, Rb, Rb+1, so the handle of a 3D or array texture is Rb+1, not Rb. Other classes: Rb."""
    a, b = i.v("Ra", RZ), i.v("Rb", RZ)
    dim = TexOps.DIMS.get(i.sym("paramA"))
    if "_b_" not in i.cls or dim is None or i.sym("scr") != "SCR":
        return b
    _, ncoord, is_array = dim
    before = (1 if is_array else 0) + ncoord   # sources ahead of the handle
    after = ((1 if i.sym("lodlc") in ("LL", "LB") else 0) + (1 if i.sym("aoffi") == "AOFFI" else 0)
             + (2 if i.op == "TLD4" and i.sym("toff") == "PTP" else 0) + (1 if i.sym("dc") == "DC" else 0))  # fmt: skip
    spots = {1: [a], 2: [a, b], 3: [a, a + 1, b], 4: [a, a + 1, b, b + 1]}.get(before + 1 + after)
    return spots[before] if spots else b


def jump_targets(insns: list) -> set[int]:
    """The pcs the program's jumps land on (words of 4 bytes, as glsl/core.py)."""
    return {i.pc + 16 + 4 * i.sv("sImm") for i in insns if i.op in JUMPS and i.has("sImm")}


def reach(insns: list, at: int, kind: str, n: int, targets: set[int]) -> str:
    """How register n came to hold its value at insns[at]: the writers back to the last unconditional one, counted, and
    whether a jump target lies between the nearest writer and the use (the straight-line trace is then a guess)."""
    guarded, k, last = 0, at - 1, None
    while k >= 0:
        if writes(insns[k], kind, n):
            last = insns[k] if last is None else last
            if insns[k].v("Pg", 7) == 7 and not insns[k].v("Pg@not", 0):
                break
            guarded += 1
        k -= 1
    base = "no unconditional writer" if k < 0 else "last writer unconditional"
    jump = last is not None and any(last.pc < t <= insns[at].pc for t in targets)
    return f"[{guarded} guarded writers, {base}{', jump between' if jump else ''}]"


def pred_writer(insns: list, at: int, kind: str, n: int) -> str:
    """The last instruction before insns[at] that wrote predicate n (kind "P" general, "UP" uniform): its mnemonic and the
    predicate operands it read (VOTEU.ANY UP0, P0; PLOP3 UP0 <- ...), to tell how a guard relates to another."""
    names = ("Pu", "Pv") if kind == "P" else ("UPu", "UPv")
    for k in range(at - 1, -1, -1):
        w = insns[k]
        if any(w.has(f) and w.v(f) == n for f in names):
            ops = [f"{f}{'!' if w.v(f + '@not', 0) else ''}={w.v(f)}" for f in ("Pp", "Pq", "Pr", "UPp", "UPq", "UPr")
                   if w.has(f) and w.v(f) != 7]  # fmt: skip
            sym = w.sym("voteop") or w.sym("bop")
            # PLOP3's table and both outputs: whether Pu is a copy of UPr (0x80 over PT, PT) or another function of them
            if w.op in ("PLOP3", "UPLOP3"):
                outs = " ".join(f"{f}={w.v(f)}" for f in ("Pu", "Pv", "UPu", "UPv") if w.has(f) and w.v(f) != 7)
                ops = [f"{f}{'!' if w.v(f + '@not', 0) else ''}={w.v(f)}" for f in ("Pp", "Pq", "Pr", "UPp", "UPq", "UPr")
                       if w.has(f)]  # fmt: skip
                ops.append(" ".join(f"{f}={w.v(f):#x}" for f in ("uimm8", "imm8", "uimm8b", "lut") if w.has(f)))
                ops.append(outs)
            return f"{w.op}{'.' + sym if sym else ''} {w.cls}{guard(w)} {' '.join(ops)}".rstrip()
    return "no write before (an input)"


def guard(i) -> str:
    g = [f"P{i.v('Pg')}" if i.v("Pg", 7) != 7 or i.v("Pg@not", 0) else "",
         f"UP{i.v('UPg')}" if i.v("UPg", 7) != 7 or i.v("UPg@not", 0) else ""]
    g = " ".join(x for x in g if x)
    return f" @{'!' if i.v('Pg@not', 0) or i.v('UPg@not', 0) else ''}{g}" if g else ""


def detail(dec, dumped: Path, keys: list[str], depth: int) -> int:
    """--keys: each texture instruction with a register handle in those programs, with every writer of the handle and,
    for an OR (LOP3/ULOP3), the chain behind each operand; jump targets between a writer and the use are counted (a
    straight-line trace may then name the wrong write). Only shapes, pcs and constant offsets are printed."""
    for code in sorted(dumped.glob("*.code")):
        if not any(code.stem.startswith(k) for k in keys):
            continue
        raw = code.read_bytes()
        stage = sph_stage(raw) or "cs"
        _, insns = dec.program(trim(raw, stage), stage)
        targets = set()
        for i in insns:
            if i.op in ("BRA", "BRX", "JMP", "CALL", "BSSY", "BREAK", "SSY", "WARPSYNC", "BSYNC") and i.has("sImm"):
                targets.add(i.pc + 16 + 4 * i.sv("sImm"))   # as glsl/core.py: words of 4 bytes
        print(f"== {code.stem[:16]} ({stage}, {len(insns)} instructions, {len(targets)} jump targets)")
        for k, i in enumerate(insns):
            ur = next((f for f in ("URc", "URb") if "urc" in i.cls and i.has(f) and i.v(f) != URZ), None)
            if ur is None and ("noConst" not in i.cls or not i.has("Rb") or i.v("Rb") == RZ):
                continue
            kind, n = ("u", i.v(ur)) if ur else ("r", handle_reg(i))
            w = writer(insns, k, kind, n)
            dims = f" [dim {i.sym('paramA')} lod {i.sym('lodlc')} Ra=R{i.v('Ra', RZ)} Rb=R{i.v('Rb', RZ)} handle R{handle_reg(i)}]" if "noConst" in i.cls else ""
            print(f"  {i.pc:#06x} {i.op} {i.cls}{guard(i)} handle {'UR' if kind == 'u' else 'R'}{n}{dims}")
            if "noConst" in i.cls:   # who wrote each register tex() may take a source from: tells where the handle really is
                a, b = i.v("Ra", RZ), i.v("Rb", RZ)
                for label, r in (("Ra", a), ("Ra+1", a + 1), ("Ra+2", a + 2), ("Rb", b), ("Rb+1", b + 1), ("Rb+2", b + 2)):
                    j = writer(insns, k, "r", r) if r != RZ else None
                    print(f"      {label} = R{r} <- " + (f"{insns[j].op} {insns[j].cls}{guard(insns[j])}" if j is not None else "(no write: an input or RZ)"))
            if i.v("Pg", 7) != 7:
                print(f"      guard P{i.v('Pg')} <- {pred_writer(insns, k, 'P', i.v('Pg'))}")
            if w is None:
                print("      no writer before it")
                continue
            wi = insns[w]
            between = sum(1 for t in targets if wi.pc < t <= i.pc)
            print(f"      written at {wi.pc:#06x} by {wi.op} {wi.cls}{guard(wi)} {consts(wi)}"
                  f" lut {wi.v('imm8', 0):#x}; {between} jump targets between" if wi.has("imm8") else
                  f"      written at {wi.pc:#06x} by {wi.op} {wi.cls}{guard(wi)} {consts(wi)}; {between} jump targets between")
            if wi.v("UPg", 7) != 7:
                print(f"      writer's guard UP{wi.v('UPg')} <- {pred_writer(insns, w, 'UP', wi.v('UPg'))}")
            if wi.v("Pg", 7) != 7:
                print(f"      writer's guard P{wi.v('Pg')} <- {pred_writer(insns, w, 'P', wi.v('Pg'))}")
            if kind == "r":
                # every write of the handle register in the program, by pc: with jump targets between, another path may
                # bring the value (the census of 06/12/2026 found MUFU as the nearest writer of handles, 6 targets between)
                allw = [x for x in insns if writes(x, "r", n)]
                print("      all writers: " + ", ".join(f"{x.pc:#06x} {x.op}{guard(x)}" for x in allw[:12])
                      + (f" (+{len(allw) - 12})" if len(allw) > 12 else ""))
                # a copy (MOV R, R; IMAD.MOV R, RZ, RZ, R): the chain behind its source
                src = (wi.v("Rb") if wi.op == "MOV" and wi.has("Rb") and not consts(wi) else
                       wi.v("Rc") if wi.op == "IMAD" and wi.v("Ra", RZ) == RZ and wi.v("Rb", RZ) == RZ and wi.has("Rc")
                       else None)  # fmt: skip
                if src is not None and src != RZ:
                    print(f"      copy of R{src} <- {' <- '.join(origin(insns, w, 'r', src, depth))}")
                    j = writer(insns, w, "r", src)
                    if j is not None and insns[j].v("Pg", 7) != 7:
                        print(f"      copy source's guard P{insns[j].v('Pg')} <- {pred_writer(insns, j, 'P', insns[j].v('Pg'))}")
            if wi.op in ("LOP3", "ULOP3"):
                for f in (("URa", "URb", "URc") if wi.op == "ULOP3" else ("Ra", "Rb", "Rc")):
                    if not wi.has(f):
                        continue
                    r = wi.v(f)
                    zero = URZ if f.startswith("U") else RZ
                    if r == zero:
                        print(f"      {f}: zero register")
                        continue
                    chain = " <- ".join(origin(insns, w, "u" if f.startswith("U") else "r", r, depth))
                    print(f"      {f} = {'UR' if f.startswith('U') else 'R'}{r} <- {chain}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--dumped", type=Path, required=True, help="the ORBITALS_SPIRV_DUMP folder of a run")
    ap.add_argument("--spec", type=Path, default=Path.cwd() / "sm86/instructions.json")
    ap.add_argument("--depth", type=int, default=4)
    ap.add_argument("--all", action="store_true", help="every dumped program, translated or not (a check of the tool)")
    ap.add_argument("--tex", action="store_true", help="texture handles in a register (tex.py tex_key) instead")
    ap.add_argument("--failed", type=Path, help="only the programs listed in this failed.tsv or failed-setup.tsv")
    ap.add_argument("--bare", action="store_true", help="shapes with the constant banks but not their offsets")
    ap.add_argument("--why", action="store_true",
                    help="for each refused program, why the translator's own tracking lost the handle (one line a program)")
    ap.add_argument("--keys", default="", help="comma-separated program key prefixes: for each texture instruction "
                    "of those programs, the writers of its handle register and of each operand of an OR")
    a = ap.parse_args()
    if not a.spec.is_file():
        print(f"{a.spec} missing: run dumped_shaders.py once (it builds it), or give --spec", file=sys.stderr)
        return 1
    global BARE
    BARE = a.bare
    only = None
    if a.failed:
        only = {h for line in a.failed.read_text(encoding="utf-8", errors="replace").splitlines()
                for h in line.partition("\t")[2].split() if len(h) == 64}  # fmt: skip
    if a.why:
        a.tex = True   # the census of the refused texture handles, one line a program
        why_install()
    dec = Decoder(a.spec)
    keys = [k.strip().lower() for k in a.keys.split(",") if k.strip()]
    if keys:
        return detail(dec, a.dumped, keys, a.depth)
    shapes, progs, why = Counter(), Counter(), Counter()
    examples: dict[str, list[str]] = {}
    failing = 0
    for code in sorted(a.dumped.glob("*.code")):
        if only is not None and code.stem not in only:
            continue
        raw = code.read_bytes()
        stage = sph_stage(raw) or "cs"
        sph, insns = dec.program(trim(raw, stage), stage)
        targets = jump_targets(insns)
        ctl = code.with_suffix(".ctl")
        WHY.clear()
        try:
            glsl.translate(sph, insns, stage, glsl.compute_shape(ctl.read_bytes()) if stage == "cs" else None, b"")
            if not a.all:
                continue
        except glsl.Unsupported as e:
            want = "texture handle in a register" if a.tex else "not a traced storage buffer"
            if want not in str(e) and not a.all:
                continue
            why[str(e)] += 1
        except Exception:   # noqa: BLE001 (a translator error is not this census's question)
            if not a.all:
                continue
        failing += 1
        if a.why:
            line = WHY[-1] if WHY else "(refused for another reason)"
            shapes[line] += 1
            progs[line] += 1
            examples.setdefault(line, []).append(code.stem[:16])
            continue
        seen = set()
        for k, i in enumerate(insns):
            if a.tex:   # texture instructions whose handle is a register: general (noConst) or uniform (_urc_)
                ur = next((f for f in ("URc", "URb") if "urc" in i.cls and i.has(f) and i.v(f) != URZ), None)
                if ur is None and ("noConst" not in i.cls or not i.has("Rb") or i.v("Rb") == RZ):
                    continue
                kind, reg = ("u", i.v(ur)) if ur else ("r", handle_reg(i))
                chain = " <- ".join(origin(insns, k, kind, reg, a.depth))
                guard = " predicated" if i.v("Pg", 7) != 7 or i.v("Pg@not", 0) else ""
                shape = (f"{i.op} {i.cls}{guard}: {'UR' if ur else 'R'} <- {chain} "
                         f"{reach(insns, k, kind, reg, targets)}")
            else:
                base = next((i.v(f) for f in BASES if i.has(f)), None)
                if base is None or base == URZ:
                    continue
                chain = " <- ".join(origin(insns, k, "u", base, a.depth))
                shape = f"{i.op} {i.cls}: UR <- {chain}"
            shapes[shape] += 1
            if shape not in seen:
                seen.add(shape)
                progs[shape] += 1
    what = "texture handle" if a.tex else "base"
    print(f"{failing} dumped programs {'looked at' if a.all else f'fail on an untraced {what}'}")
    for w, c in why.most_common():
        print(f"  {c:4} {w}")
    print(f"{'register-handle texture instructions' if a.tex else 'uniform-base accesses'} in them, by the origin "
          f"of the {what} (instructions, programs):")
    for s, c in shapes.most_common(40 if a.why else 25):
        print(f"  {c:5} {progs[s]:4}  {s}" + (f"   e.g. {', '.join(examples[s][:3])}" if a.why else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())

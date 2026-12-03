"""udot_check.exe: does the installed setup lift the vector UDOT of Orbitals' main (NUP 327680: 9 of them)?

Why: v0.5.0 lifted them as rt_udf traps (the game stops if it reaches one); the fix is in recomp/simd_c.py. This reads
exefs/main of the game folder, finds every vector UDOT word in its .text and lifts each with the setup's own lifter
(<game>/setup/src/recomp, the one the setup generates the game code with), so it checks the installed package, not
this tool's copy. Expected with the fix: "9 UDOT (vector) ...; 9 lifted, 0 still traps".

Usage: put udot_check.exe in the game folder (next to orbitals-together.exe) and double-click it, or
       udot_check.exe [GAME_FOLDER]          (the folder with setup\\src\\recomp and exefs\\main)
       udot_check.exe --selftest FOLDER      (FOLDER/recomp or FOLDER/setup/src/recomp: three known words, no dump)
Exit code 0 when every UDOT is lifted, 1 when one still traps, 2 when a file is missing.
"""

import collections  # noqa: F401  the lifter's imports, bundled into the executable (it imports them at run time)
import functools  # noqa: F401
import re  # noqa: F401
import struct  # noqa: F401
import sys
from pathlib import Path

import lz4.block  # noqa: F401  recomp/nso.py
import numpy as np

MASK, UDOT = 0xBFE0FC00, 0x2E809400
KNOWN = (0x2E829420, 0x6E859463, 0x2E819400)  # UDOT v0.2s/v3.4s/v0.2s: Q=0, Q=1 with Rd = Rn, Rd = Rm


def here() -> Path:
    return Path(sys.executable).parent if getattr(sys, "frozen", False) else Path.cwd()


def recomp_of(folder: Path) -> Path | None:
    for p in (folder / "setup" / "src" / "recomp", folder / "recomp"):
        if (p / "lifter.py").is_file():
            return p
    return None


def lift_all(lift, Unsupported, words):
    bad = 0
    for pc, w in words:
        try:
            ins = lift.lift(w, 0x8000000 + pc)
            ok = ins.kind == "op" and "rt_udf" not in ins.code
        except Unsupported:
            ok = False
        bad += not ok
        print(f"main+{pc:#x}  {w:08x}  {'ok' if ok else 'TRAP'}")
    return bad


def main() -> int:
    args = sys.argv[1:]
    selftest = bool(args) and args[0] == "--selftest"
    folder = Path(args[1] if selftest and len(args) > 1 else args[0] if args and not selftest else here())
    rc = recomp_of(folder)
    if rc is None:
        print(f"no setup\\src\\recomp in {folder}: put udot_check.exe in the game folder, or give that folder")
        return 2
    sys.path.insert(0, str(rc))
    from lifter import Lifter, Unsupported

    lift = Lifter(0x8000000, "c")
    print(f"lifter: {rc}")
    if selftest:
        bad = lift_all(lift, Unsupported, [(4 * k, w) for k, w in enumerate(KNOWN)])
        print(f"{len(KNOWN)} known UDOT (vector); {len(KNOWN) - bad} lifted, {bad} still traps")
        return 1 if bad else 0
    from nso import Nso

    main_nso = folder / "exefs" / "main"
    if not main_nso.is_file():
        print(f"no {main_nso}: the setup copies exefs\\ into the game folder; give the folder that has it")
        return 2
    nso = Nso(str(main_nso))
    off, size = nso.text
    words = np.frombuffer(bytes(nso.image), dtype="<u4", count=size // 4, offset=off)
    hits = np.nonzero((words & MASK) == UDOT)[0]
    bad = lift_all(lift, Unsupported, [(off + 4 * int(i), int(words[i])) for i in hits])
    print(f"{len(hits)} UDOT (vector) in {main_nso}; {len(hits) - bad} lifted, {bad} still traps")
    return 1 if bad else 0


if __name__ == "__main__":
    code = main()
    if getattr(sys, "frozen", False) and len(sys.argv) < 2:   # double-clicked: keep the window open
        input("Press Enter to close")
    sys.exit(code)

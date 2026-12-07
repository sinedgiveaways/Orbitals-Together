#!/usr/bin/env python3
"""The functions of a Windows DLL with their addresses, from the public symbols of its PDB: one `0x<rva> <name>` line each,
sorted by address.

Why: a profile (ORBITALS_PROFILE, runtime/core/diag/prof_win.c) samples addresses in orbitalgame.dll, the game code the
setup builds on the player's PC, which must not leave it. The setup links it with zig lld-link, which writes
orbitalgame.dll.pdb, but ships no llvm-nm or symbolizer to read it. This script needs only Python's standard library (the
setup's Python runs it), and its output holds names and addresses, no code: with the module base of the profile's
`module` line, a sample's RVA (address - base) names its function (the last line at or below it).

Reads the PDB's MSF 7.0 container, the DBI stream (3) for the symbol record stream, and its S_PUB32 records; a record's
segment and offset become an RVA through the DLL's section table.

Usage: python tools/analisis/pdb_publics.py orbitalgame.dll [--pdb orbitalgame.dll.pdb] [--out game-syms.txt]
"""

import argparse
import struct
import sys
from pathlib import Path

MSF_MAGIC = b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0"
S_PUB32 = 0x110E


def sections(dll: bytes) -> list[int]:
    """The VirtualAddress of each section of a PE, in order (segment n of the PDB is section n - 1)."""
    pe = struct.unpack_from("<I", dll, 0x3C)[0]
    if dll[pe : pe + 4] != b"PE\0\0":
        raise SystemExit("not a PE file")
    (nsec,) = struct.unpack_from("<H", dll, pe + 6)
    (opt,) = struct.unpack_from("<H", dll, pe + 20)
    first = pe + 24 + opt
    return [struct.unpack_from("<I", dll, first + 40 * k + 12)[0] for k in range(nsec)]


def streams(pdb: bytes) -> list[bytes]:
    """The streams of an MSF 7.0 file."""
    if not pdb.startswith(MSF_MAGIC):
        raise SystemExit("not an MSF 7.0 PDB")
    bs, _, _, dir_bytes, _, map_addr = struct.unpack_from("<6I", pdb, 32)
    ndir = (dir_bytes + bs - 1) // bs
    dir_blocks = struct.unpack_from(f"<{ndir}I", pdb, map_addr * bs)
    directory = b"".join(pdb[b * bs : (b + 1) * bs] for b in dir_blocks)[:dir_bytes]
    (n,) = struct.unpack_from("<I", directory, 0)
    sizes = struct.unpack_from(f"<{n}I", directory, 4)
    pos, out = 4 + 4 * n, []
    for size in sizes:
        if size == 0xFFFFFFFF:
            out.append(b"")
            continue
        nb = (size + bs - 1) // bs
        blocks = struct.unpack_from(f"<{nb}I", directory, pos)
        pos += 4 * nb
        out.append(b"".join(pdb[b * bs : (b + 1) * bs] for b in blocks)[:size])
    return out


def publics(pdb: bytes, secs: list[int]) -> list[tuple[int, str]]:
    """(RVA, name) of every S_PUB32 record of the PDB."""
    st = streams(pdb)
    if len(st) < 4 or len(st[3]) < 22:
        raise SystemExit("the PDB has no DBI stream")
    (sym_stream,) = struct.unpack_from("<H", st[3], 20)  # DBI header: SymRecordStream
    rec, pos, out = st[sym_stream], 0, []
    while pos + 4 <= len(rec):
        length, kind = struct.unpack_from("<HH", rec, pos)
        if kind == S_PUB32 and length >= 12:
            _, off, seg = struct.unpack_from("<IIH", rec, pos + 4)
            name = rec[pos + 14 : pos + 2 + length].split(b"\0", 1)[0].decode("utf-8", "replace")
            if 1 <= seg <= len(secs):
                out.append((secs[seg - 1] + off, name))
        pos += 2 + length
    return sorted(out)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("dll", type=Path)
    ap.add_argument("--pdb", type=Path, help="default: <dll>.pdb, else <dll stem>.pdb")
    ap.add_argument("--out", type=Path, help="default: standard output")
    a = ap.parse_args()
    pdb = a.pdb or next(
        (p for p in (a.dll.with_name(a.dll.name + ".pdb"), a.dll.with_suffix(".pdb")) if p.is_file()), None
    )
    if pdb is None or not pdb.is_file():
        raise SystemExit(f"no PDB next to {a.dll} ({a.dll.name}.pdb or {a.dll.stem}.pdb): pass --pdb")
    syms = publics(pdb.read_bytes(), sections(a.dll.read_bytes()))
    text = "".join(f"0x{rva:08x} {name}\n" for rva, name in syms)
    if a.out:
        a.out.write_text(text, encoding="utf-8")
        print(f"{len(syms)} functions from {pdb} -> {a.out}", file=sys.stderr)
    else:
        sys.stdout.write(text)


if __name__ == "__main__":
    main()

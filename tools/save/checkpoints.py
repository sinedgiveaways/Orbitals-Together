# /// script
# requires-python = ">=3.11"
# ///
r"""The checkpoints of Orbitals' levels, the names a save resumes at, for the F1 menu's Level tab (checkpoints.txt).

Why apart from tools/shaders/iostore.py: iostore.py is part of the setup's shader key (tools/prepare/shaderstep.py
translator_key), so a change there made every player's setup translate all the shaders again (owner, 08/12/2026). This
file reads the containers' directory index and the levels' name batches itself and only borrows iostore.py's reader.

Usage (Windows, from the game folder; the names are the game's and stay on the player's machine):
  setup\python\python.exe setup\src\tools\save\checkpoints.py romfs --exe orbitals-together.exe > checkpoints.txt
Lines: "checkpoint<TAB>name<TAB>levels", "name<TAB>...", "asset name<TAB>..."; the menu reads the first two kinds.
"""

import argparse
import re
import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "shaders"))
from iostore import FLAG_INDEXED, FLAG_SIGNED, HEADER_SIZE, Chunk, IoStoreError, Toc, find_utocs, oodle_batch  # noqa: E402


def dir_index(toc: Toc) -> bytes:
    """The directory index after the table of contents' blocks and compression methods (FIoStoreTocHeader: entries of
    12 + 10 bytes, seeds and no-hash entries of 4, blocks of 12, method names; signatures, when signed, before it)."""
    d = toc.path.read_bytes()
    n_entries, n_blocks, _, n_methods, method_len = struct.unpack_from("<IIIII", d, 16 + 8)
    (n_seeds,) = struct.unpack_from("<I", d, 16 + 68)
    (n_no_hash,) = struct.unpack_from("<I", d, 16 + 80)
    o = HEADER_SIZE + n_entries * 22 + n_seeds * 4 + n_no_hash * 4 + n_blocks * 12 + n_methods * method_len
    if not toc.flags & FLAG_INDEXED or toc.flags & FLAG_SIGNED:
        return b""
    return d[o : o + toc.dir_index_size]


def directory(toc: Toc) -> tuple[str, list[str]]:
    """The mount point and the file paths of the container's directory index (FIoDirectoryIndexResource: an FString
    mount point, directory entries of four u32 (name, first child, next sibling, first file), file entries of three
    (name, next file, user data), then the string table; ~0 ends a list or names the root)."""
    d, o = dir_index(toc), 0
    if not d:
        raise IoStoreError(f"{toc.path}: no directory index (flags {toc.flags:#x})")

    def fstring() -> str:
        nonlocal o
        (n,) = struct.unpack_from("<i", d, o)
        o += 4
        if n >= 0:
            s = d[o : o + n].rstrip(b"\0").decode("utf-8", "replace")
            o += n
        else:
            s = d[o : o - 2 * n].decode("utf-16-le", "replace").rstrip("\0")
            o += -2 * n
        return s

    def entries(width: int) -> list[tuple[int, ...]]:
        nonlocal o
        (n,) = struct.unpack_from("<I", d, o)
        o += 4
        out = [struct.unpack_from(f"<{width}I", d, o + k * 4 * width) for k in range(n)]
        o += n * 4 * width
        return out

    mount = fstring()
    dirs, files = entries(4), entries(3)
    (n,) = struct.unpack_from("<I", d, o)
    o += 4
    names = [fstring() for _ in range(n)]
    toc.dir_parts = (dirs, files, names)
    return mount, sorted(directory_entries(dirs, files, names))


def directory_entries(dirs, files, names) -> dict[str, int]:
    """Each file's path and its user data, the index of its chunk in the table of contents."""
    none = 0xFFFFFFFF
    out: dict[str, int] = {}
    stack = [(0, "")] if dirs else []
    while stack:
        i, prefix = stack.pop()
        name, child, sibling, first_file = dirs[i]
        here = prefix + (names[name] + "/" if name != none else "")
        f = first_file
        while f != none:
            out[here + names[files[f][0]]] = files[f][2]
            f = files[f][1]
        if sibling != none:
            stack.append((sibling, prefix))
        if child != none:
            stack.append((child, here))
    return out


def read_decoded(toc: Toc, chunks: list[Chunk], ucas, exe: Path, work: Path) -> list[bytes | None]:
    """The chunks' bytes with their blocks decompressed: stored blocks as they are, the others through
    orbitals-together --oodle-batch (Oodle; another method gives None for that chunk)."""
    streams: list[tuple[int, bytes]] = []
    plan: list[list[tuple[int, int]] | None] = []  # per chunk: (block, stream index or -1 when stored)
    stored: dict[int, bytes] = {}
    for c in chunks:
        first = c.offset // toc.block_size
        last = (c.offset + c.length - 1) // toc.block_size if c.length else first - 1
        parts: list[tuple[int, int]] | None = []
        for k in range(first, last + 1):
            b = toc.blocks[k]
            ucas.seek(b.offset)
            data = ucas.read(b.compressed)
            if b.method == 0:
                stored[k] = data
                parts.append((k, -1))
            elif toc.method_name(b).lower().startswith("oodle"):
                streams.append((b.uncompressed, data))
                parts.append((k, len(streams) - 1))
            else:
                parts = None
                break
        plan.append(parts)
    decoded = oodle_batch(exe, streams, work) if streams else []
    out: list[bytes | None] = []
    for c, parts in zip(chunks, plan):
        if parts is None:
            out.append(None)
            continue
        buf = bytearray()
        ok = True
        for k, si in parts:
            piece = stored[k] if si < 0 else decoded[si]
            if piece is None:
                ok = False
                break
            buf += piece
        start = c.offset - (c.offset // toc.block_size) * toc.block_size
        out.append(bytes(buf[start : start + c.length]) if ok else None)
    return out


# A checkpoint's name as the save holds it: "<Area> - <Checkpoint>" (AsteroidFields - FirstArrival)
CHECKPOINT = re.compile(r"^[A-Za-z][^\x00-\x1f]* - [^\x00-\x1f]+$")
RAW_CHECKPOINT = re.compile(rb"[A-Z][A-Za-z0-9]{2,40} - [A-Za-z0-9][A-Za-z0-9 _'()-]{1,80}")
NAME_HASH_VERSION = struct.pack("<Q", 0xC1640000)  # FNameHash's algorithm id, after a name batch's two counts


def name_batches(data: bytes) -> list[str]:
    """The names of the package's name batches: u32 count, u32 string bytes, u64 hash version, a u64 hash per name,
    a 2-byte big-endian header per name (bit 15: UTF-16, the rest: length), then the strings back to back. A regex over
    the raw bytes ran the names together ("...On Checkpoint Loaded")."""
    out: list[str] = []
    at = data.find(NAME_HASH_VERSION)
    while at >= 8:
        num, nbytes = struct.unpack_from("<II", data, at - 8)
        hdr = at + 8 + 8 * num
        strings = hdr + 2 * num
        if 0 < num < 1 << 20 and strings + nbytes <= len(data):
            o, names = strings, []
            for k in range(num):
                h = data[hdr + 2 * k] << 8 | data[hdr + 2 * k + 1]
                wide, n = h >> 15, h & 0x7FFF
                if wide:
                    o += o & 1
                    names.append(data[o : o + 2 * n].decode("utf-16-le", "replace"))
                    o += 2 * n
                else:
                    names.append(data[o : o + n].decode("latin-1"))
                    o += n
            if o - strings <= nbytes + 1:
                out += names
        at = data.find(NAME_HASH_VERSION, at + 8)
    return out


def chapter_order(names: list[str], data: bytes, known: set[str]) -> tuple[list[str], str]:
    """The checkpoints among a package's names, in the order its export data refers to them. A name in serialized
    properties is its index in the package's name map then a u32 number (FMappedName: the index of a package name,
    its two type bits 0), so each checkpoint's index followed by 0 is searched past the end of the name batch, and the
    first place each is found orders them. When one is not found, the name batch's order ("names")."""
    picks = [(k, n.strip()) for k, n in enumerate(names) if n.strip() in known]
    seen: set[str] = set()
    picks = [(k, n) for k, n in picks if not (n in seen or seen.add(n))]
    at = data.find(NAME_HASH_VERSION)
    start = 0
    if at >= 8:
        num, nbytes = struct.unpack_from("<II", data, at - 8)
        start = at + 8 + 8 * num + 2 * num + nbytes
    where = {n: data.find(struct.pack("<II", k, 0), start) for k, n in picks}
    if picks and all(v >= 0 for v in where.values()):
        order = sorted(picks, key=lambda p: where[p[1]])
        return [n for _, n in order], "data (offsets " + ", ".join(f"{where[n]:#x}" for _, n in order) + ")"
    return [n for _, n in picks], "names"


def cmd_checkpoints(utocs: list[Path], exe: Path, ext: str) -> int:
    """Every string shaped like a checkpoint name in the levels (.umap) of the containers, with the levels holding it."""
    found: dict[str, set[str]] = {}
    chapters: dict[str, tuple[list[str], bytes]] = {}  # chapter assets (ChapterDataAsset): names and bytes
    for utoc in utocs:
        toc = Toc(utoc)
        try:
            directory(toc)
        except IoStoreError as e:
            print(f"iostore: {e}; skipped", file=sys.stderr)
            continue
        entries = directory_entries(*toc.dir_parts)
        # the levels, and the assets whose path names checkpoints, saves or progress (their data tables)
        hint = ("checkpoint", "savedata", "progress", "globalflag", "teleport", "chapter")
        wanted = [
            (p, i)
            for p, i in sorted(entries.items())
            if i < len(toc.chunks)
            and (p.lower().endswith(ext) or (p.lower().endswith(".uasset") and any(h in p.lower() for h in hint)))
        ]
        with open(toc.ucas, "rb") as ucas, tempfile.TemporaryDirectory() as tmp:
            for at in range(0, len(wanted), 64):  # a batch of levels per --oodle-batch run
                part = wanted[at : at + 64]
                for (path, _), data in zip(
                    part, read_decoded(toc, [toc.chunks[i] for _, i in part], ucas, exe, Path(tmp))
                ):
                    if data is None:
                        print(f"iostore: {path}: not decoded", file=sys.stderr)
                        continue
                    names = name_batches(data)
                    if not names:  # no batch where expected: the strings of the raw bytes, as before
                        names = [m.group().decode("latin-1") for m in RAW_CHECKPOINT.finditer(data)]
                        print(f"iostore: {path}: no name batch, raw strings", file=sys.stderr)
                    asset = not path.lower().endswith(ext)
                    if asset and "chapter" in path.lower():
                        chapters[path] = (names, data)
                    for name in names:
                        # "On Checkpoint Loaded: X": a level reacts to checkpoint X, whatever its form
                        if name.startswith("On Checkpoint Loaded: "):
                            key = "checkpoint\t" + name[len("On Checkpoint Loaded: ") :].strip()
                        elif CHECKPOINT.match(name):
                            key = "name\t" + name.strip()
                        elif asset and len(name) > 3 and not name.startswith("/"):
                            key = "asset name\t" + name.strip()
                        else:
                            continue
                        found.setdefault(key, set()).add(path.rsplit("/", 1)[-1])
    for key in sorted(found):  # kind, name, where
        print(f"{key}\t{', '.join(sorted(found[key]))}")
    # The chapters the game's episode select offers. Orbitals keeps them in one data asset (DA_ChapterSelect_MainStoryLine:
    # the 12 start checkpoints, the owner's game of 08/12/2026): the asset's names that are checkpoints of the levels,
    # in the order its data refers to them (chapter_order). The name batch's own order is not the chapters' (the
    # first list, 08/12/2026, came out shuffled). Read by the F1 menu's Level tab (ui/menu/settings_tabs.cpp).
    known = {k.split("\t", 1)[1] for k in found if k.startswith(("checkpoint\t", "name\t"))}
    for path in sorted(chapters):
        names, data = chapters[path]
        hits, how = chapter_order(names, data, known)
        for h in hits:
            print(f"chapter\t{h}\t{path}")
        print(f"chapters: {path}: {len(names)} names, checkpoints in {how} order {hits}", file=sys.stderr)
    print(f"{len(found)} names, {len(chapters)} chapter assets", file=sys.stderr)
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("utoc", nargs="+", type=Path, help="romfs (the folder) or .utoc files")
    ap.add_argument(
        "--exe", type=Path, required=True, help="orbitals-together(.exe): its --oodle-batch decodes the levels"
    )
    ap.add_argument("--ext", default=".umap", help="the level files (.umap)")
    a = ap.parse_args()
    return cmd_checkpoints(find_utocs(a.utoc), a.exe, a.ext)


if __name__ == "__main__":
    sys.exit(main())

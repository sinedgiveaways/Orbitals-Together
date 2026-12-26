#!/usr/bin/env python3
"""The files a project shares with sinedgiveaways/bibliotheque-commune (the shared library of MKW Together and Orbitals
Together): copied into the project from a checkout of the library, and checked against the copy that was made.

Why: the two start screens had the same files edited apart (launcher_look, launcher_lastrun, launcher_players: 92 to
100 % the same lines, 26/12/2026). The library holds one version; each project keeps a copy at the places its build
already knows, so nothing changes for its build, its releases or the players' setup, and its CI needs no access to the
library (it is private): tools/common/common.lock.json gives each copied file's SHA-256, and --check compares them.
A copied file changed by hand fails the check: the change goes to the library, then comes back by sync.

The map (library path -> project path) is the library's common.json; the project's own settings for the shared files
are in runtime/ui/launcher/common_config.h, which the library does not hold.

Usage: uv run tools/common/sync.py --from ../bibliotheque-commune   (copy, write the lock; commit both)
       uv run tools/common/sync.py --check                           (CI: the copies are the library's)
"""

import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LOCK = ROOT / "tools/common/common.lock.json"


def digest(path: Path) -> str:
    """The SHA-256 of a text file with its line ends as LF: a Windows checkout (core.autocrlf, the CI's Windows job)
    turns them into CRLF, which is no change of the file."""
    return hashlib.sha256(path.read_bytes().replace(b"\r\n", b"\n")).hexdigest()


def sync(lib: Path) -> None:
    files = json.loads((lib / "common.json").read_text(encoding="utf-8"))
    commit = subprocess.run(["git", "-C", str(lib), "rev-parse", "HEAD"], capture_output=True, text=True, check=True)
    dirty = subprocess.run(["git", "-C", str(lib), "status", "--porcelain"], capture_output=True, text=True, check=True)
    if dirty.stdout.strip():
        sys.exit(f"{lib}: uncommitted changes; commit them in the library first")
    lock = {"library": "sinedgiveaways/bibliotheque-commune", "commit": commit.stdout.strip(), "files": {}}
    for src, dst in sorted(files.items()):
        target = ROOT / dst
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes((lib / src).read_bytes())
        lock["files"][dst] = digest(target)
        print(f"{src} -> {dst}")
    LOCK.write_text(json.dumps(lock, indent=2) + "\n", encoding="utf-8")
    print(f"{LOCK.relative_to(ROOT)}: library at {lock['commit'][:10]}")


def check() -> int:
    lock = json.loads(LOCK.read_text(encoding="utf-8"))
    bad = []
    for dst, want in sorted(lock["files"].items()):
        path = ROOT / dst
        if not path.is_file():
            bad.append(f"{dst}: missing")
        elif digest(path) != want:
            bad.append(f"{dst}: changed here, not in the library")
    for line in bad:
        print(line)
    if bad:
        print("Edit these in sinedgiveaways/bibliotheque-commune, then: uv run tools/common/sync.py --from <checkout>")
        return 1
    print(f"{len(lock['files'])} shared files match the library at {lock['commit'][:10]}")
    return 0


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--from", dest="lib", type=Path, help="a checkout of bibliotheque-commune: copy its files here")
    g.add_argument("--check", action="store_true", help="the copies match the lock (no access to the library needed)")
    args = ap.parse_args()
    if args.check:
        sys.exit(check())
    sync(args.lib.resolve())


if __name__ == "__main__":
    main()

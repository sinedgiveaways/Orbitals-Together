"""The diagnostic zip: what a developer needs to read a player's problem, in one file the player sends.

Why: a report needed three messages (the log, the setup log, the machine) and the player's system had to be guessed.
The start screen's Game files page runs this and shows the file it made. It reads the game folder and the machine and
writes one zip; it never changes, moves or deletes the player's files and sends nothing anywhere.

In the zip:
    diagnostic.txt   the version, the OS, CPU, RAM and free disk, the files the setup leaves (present or not, their
                     size, never their content), the setup's state and the game's settings in the environment
    logs/            logs/orbitals*.log (this run's and the earlier ones) and logs/setup.log, the last 25 MiB of each
    orbitals.ini, setup-state.json, recomplauncher.json, spirv/failed-setup.tsv     when they exist
    captures/<date-time>/   the latest session of the diagnostic mode (ORBITALS_DIAGNOSTIC, runtime/core/diag/capture.c):
                     its index, flight-recorder tables, the text files of its Vulkan dumps (passes.txt, images.txt,
                     occlusion.txt, oqdraws.txt)
                     and its screenshots, the copies at most 1280 wide (cap-N-small.png) before the full ones, at most
                     20 MiB. Not the dumps' images and buffers: those are the game's textures and
                     shaders, sent privately when a developer asks for them.
Never in it: the game's files (exefs, romfs, aoc), the saves (profile/) and the shaders. The Windows user name in a path
(C:\\Users\\<name>) is replaced with <user>; other names a path holds (a network share's, a folder's) are not. A
https://<words>.trycloudflare.com address, the browser stream's room (whoever has it can take the free seat), is replaced
with https://<hidden>.trycloudflare.com in every file, and Steam's guest link of Remote Play Together with <hidden guest link>:
logs of versions before 0.6.9 held both. Of the environment only
RECOMPLAUNCHER, RECOMPLAUNCHER_VERSION, RECOMPLAUNCHER_MODE, RECOMPLAUNCHER_PAD and the ORBITALS_* settings (but a name
with SECRET, TOKEN, KEY, PASS, AUTH, CRED or COOKIE in it) are written: nothing else of it is the report's business.

Output: the last line on stdout, for the start screen: "done <path of the zip>" (exit 0) or "error <why>" (exit 1).
Usage: python diagzip.py --game DIR --version VERSION [--out DIR]
The zip goes to <game>/diagnostic/orbitals-diagnostic-<date>.zip; the five newest of those stay, older ones are removed.
"""

import argparse
import ctypes
import getpass
import os
import platform
import re
import shutil
import sys
import time
import zipfile
from pathlib import Path

TAIL = 25 * 1024 * 1024  # a log longer than this keeps its last 25 MiB
KEEP = 5  # the diagnostic zips kept in the folder
CAPTURE_LIMIT = 20 * 1024 * 1024  # under GitHub's 25 MiB attachment limit, with the logs compressed beside them
CAPTURE_TEXT = (
    "passes.txt",
    "images.txt",
    "occlusion.txt",
    "oqdraws.txt",
)  # of each dump-N/: what each pass drew and bound, no pixels
TEXT_FILES = ["orbitals.ini", "setup-state.json", "recomplauncher.json", "spirv/failed-setup.tsv"]
# What the setup leaves (tools/prepare/prepare.py): present or not, and their size. Never their content.
LEFT = [
    "orbitalgame.dll",
    "orbitalgame.so",
    "orbitalgame.id",
    "setup-complete",
    "setup-state.json",
    "exefs/main",
    "orbitals.ini",
    "sm86/instructions.json",
    "spirv/failed-setup.tsv",
    "pipeline-cache.bin",
]


# The browser stream's address (runtime/stream/stream_win.c): a secret, as the room is whoever has it
ROOM_URL = re.compile(r"(?i)https?://[^\s\"'<>]*trycloudflare\.com[^\s\"'<>]*")
# ... and Steam's guest link of Remote Play Together (steam/steam_rpt.c), which lets anyone join
GUEST_URL = re.compile(r"(?i)(steam: guest link )https?://\S+|https?://s\.team/\S+")
# What of the environment the report needs: the launcher's own variables, and the game's settings but a secret's name
ENV_EXACT = {"RECOMPLAUNCHER", "RECOMPLAUNCHER_VERSION", "RECOMPLAUNCHER_MODE", "RECOMPLAUNCHER_PAD"}
SECRET_NAME = re.compile(r"(?i)SECRET|TOKEN|KEY|PASS|AUTH|CRED|COOKIE")


def env_shown(name: str) -> bool:
    return name in ENV_EXACT or (name.startswith("ORBITALS_") and not SECRET_NAME.search(name))


def redactor() -> "callable":
    """The room's address as https://<hidden>.trycloudflare.com, and the Windows user name in a path as
    C:\\Users\\<user> (also with doubled backslashes, in JSON, and with /)."""

    def room(text: str) -> str:
        text = GUEST_URL.sub(lambda m: (m.group(1) or "") + "<hidden guest link>", text)
        return ROOM_URL.sub("https://<hidden>.trycloudflare.com", text)

    try:
        user = getpass.getuser()
    except Exception:  # noqa: BLE001  no user name to find: nothing to hide
        return room
    if not user:
        return room
    pattern = re.compile(r"(?i)([\\/]+Users[\\/]+)" + re.escape(user) + r"(?![\w.-])")
    return lambda text: pattern.sub(r"\1<user>", room(text))


def tail_bytes(path: Path) -> tuple[bytes, bool]:
    """The file's content, or its last TAIL bytes (and True) when it is longer."""
    with path.open("rb") as f:
        size = f.seek(0, 2)
        cut = size > TAIL
        f.seek(max(0, size - TAIL))
        data = f.read()
    if cut:  # start at a line: the cut may be inside one
        data = data[data.find(b"\n") + 1 :]
    return data, cut


def ram_gb() -> str:
    try:
        if sys.platform == "win32":

            class Mem(ctypes.Structure):
                _fields_ = [("length", ctypes.c_ulong), ("load", ctypes.c_ulong), ("total", ctypes.c_ulonglong),
                            ("avail", ctypes.c_ulonglong), ("tpage", ctypes.c_ulonglong),
                            ("apage", ctypes.c_ulonglong), ("tvirt", ctypes.c_ulonglong),
                            ("avirt", ctypes.c_ulonglong), ("ext", ctypes.c_ulonglong)]  # fmt: skip

            m = Mem()
            m.length = ctypes.sizeof(Mem)
            if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m)):
                return f"{m.total / 2**30:.1f} GB, {m.avail / 2**30:.1f} GB free"
        else:
            for line in Path("/proc/meminfo").read_text().splitlines():
                if line.startswith("MemTotal:"):
                    return f"{int(line.split()[1]) / 2**20:.1f} GB"
    except Exception:  # noqa: BLE001  a machine fact that cannot be read is "unknown", not a failure
        pass
    return "unknown"


def cpu_name() -> str:
    if sys.platform == "win32":
        try:
            import winreg

            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DESCRIPTION\System\CentralProcessor\0") as k:
                return str(winreg.QueryValueEx(k, "ProcessorNameString")[0]).strip()
        except Exception:  # noqa: BLE001
            pass
    return platform.processor() or "unknown"


def report(game: Path, version: str, hide) -> str:
    out = [f"Orbitals Together diagnostic, made {time.strftime('%Y-%m-%d %H:%M:%S')}", f"Version: {version}"]
    out.append(f"OS: {platform.platform()}")
    out.append(f"CPU: {cpu_name()}, {os.cpu_count()} logical processors")
    out.append(f"RAM: {ram_gb()}")
    try:
        free = shutil.disk_usage(game).free / 2**30
        out.append(f"Free disk on the game's drive: {free:.1f} GB")
    except OSError as e:
        out.append(f"Free disk: unknown ({e})")
    out.append(f"Game folder: {hide(str(game))} ({len(str(game))} characters)")
    out.append("")
    out.append("Files the setup leaves (size in bytes, or missing):")
    for rel in LEFT:
        p = game / rel
        out.append(f"  {rel}: {p.stat().st_size if p.is_file() else 'missing'}")
    spirv = game / "spirv"
    out.append(f"  spirv/*.spv: {sum(1 for _ in spirv.glob('*.spv')) if spirv.is_dir() else 'no folder'}")
    out.append("")
    out.append("Environment:")
    shown = [k for k in sorted(os.environ) if env_shown(k)]
    out.extend(f"  {k}={hide(os.environ[k])}" for k in shown)
    if not shown:
        out.append("  no ORBITALS_* or RECOMPLAUNCHER* variable")
    return "\n".join(out) + "\n"


def clean_old(folder: Path) -> None:
    zips = sorted(folder.glob("orbitals-diagnostic-*.zip"), key=lambda p: p.stat().st_mtime, reverse=True)
    for old in zips[KEEP:]:
        old.unlink(missing_ok=True)


def add_captures(z: zipfile.ZipFile, game: Path, hide, notes: list[str]) -> None:
    """The newest captures/<date-time>/ session with a capture or a flight-recorder dump: text first, then screenshots."""
    root = game / "captures"
    if not root.is_dir():
        return
    sessions = sorted((p for p in root.iterdir() if p.is_dir() and re.fullmatch(r"\d{8}-\d{6}", p.name)), reverse=True)
    for session in sessions:
        texts = [session / "captures.tsv", *sorted(session.glob("flight/*/frames.tsv"))]
        dumps = sorted(p for p in session.glob("dump-*") if p.is_dir() and re.fullmatch(r"dump-\d+", p.name))
        texts += [d / name for d in dumps for name in CAPTURE_TEXT]
        # the copies at most 1280 wide first (runtime/gfx/nvn/host/gfx_present.c save_small), then the full shots if room
        small = sorted(p for p in session.glob("cap-*-small.png") if re.fullmatch(r"cap-\d+-small\.png", p.name))
        full = sorted(p for p in session.glob("cap-*.png") if re.fullmatch(r"cap-\d+\.png", p.name))
        shots = small + full
        shots += sorted(session.glob("flight/*/f*.png"))
        files = [p for p in [*texts, *shots] if p.is_file() and not p.is_symlink()]
        if not files:
            continue
        left, written, omitted = CAPTURE_LIMIT, 0, 0
        for p in files:
            n = p.stat().st_size
            if n > left:
                omitted += 1
                continue
            rel = p.relative_to(game).as_posix()
            if p.suffix in {".tsv", ".txt"}:
                z.writestr(rel, hide(p.read_text(encoding="utf-8", errors="replace")))
            else:
                z.write(p, rel)
            left -= n
            written += 1
        note = f"captures/{session.name}: {written} files"
        if omitted:
            note += f", {omitted} left out by the {CAPTURE_LIMIT // 2**20} MiB limit"
        if dumps:
            note += "; the Vulkan dumps' images stay in the game's captures folder"
        notes.append(note)
        return


def main() -> None:
    sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--game", required=True, type=Path)
    ap.add_argument("--version", default="unknown")
    ap.add_argument("--out", type=Path, help="the folder of the zip (default: <game>/diagnostic)")
    a = ap.parse_args()
    game = a.game.absolute()
    if not game.is_dir():
        print(f"error the game folder is not there: {game}")
        sys.exit(1)
    hide = redactor()
    folder = (a.out or game / "diagnostic").absolute()
    zpath = folder / f"orbitals-diagnostic-{time.strftime('%Y%m%d-%H%M%S')}.zip"
    try:
        folder.mkdir(parents=True, exist_ok=True)
        notes = []
        with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
            z.writestr("diagnostic.txt", report(game, a.version, hide))
            logs = sorted((game / "logs").glob("orbitals*.log")) + [game / "logs/setup.log"]
            for p in logs:
                if p.is_file():
                    data, cut = tail_bytes(p)
                    if cut:
                        notes.append(f"logs/{p.name}: only its last {TAIL // 2**20} MiB")
                    z.writestr(f"logs/{p.name}", hide(data.decode("utf-8", "replace")))
            for rel in TEXT_FILES:
                p = game / rel
                if p.is_file():
                    z.writestr(rel, hide(p.read_text(encoding="utf-8", errors="replace")))
            add_captures(z, game, hide, notes)
            if notes:
                z.writestr("notes.txt", "\n".join(notes) + "\n")
        clean_old(folder)
    except OSError as e:
        zpath.unlink(missing_ok=True)
        print(f"error {e}")
        sys.exit(1)
    print(f"done {zpath}")


if __name__ == "__main__":
    main()

"""The diagnostic zip: what a developer needs to read a player's problem, in one file the player sends.

Why: a report needed three messages (the log, the setup log, the machine) and the player's system had to be guessed.
The start screen's Game files page runs this and shows the file it made. It reads the game folder and the machine and
writes one zip; it never changes, moves or deletes the player's files and sends nothing anywhere.

In the zip:
    diagnostic.txt   the version, the OS, CPU, RAM and free disk, the files the setup leaves (present or not, their
                     size, never their content), the setup's state and the game's settings in the environment
    logs/            logs/orbitals*.log (this run's and the earlier ones) and logs/setup.log, the last 25 MiB of each
    orbitals.ini, setup-state.json, recomplauncher.json, spirv/failed-setup.tsv     when they exist
    captures/        with --captures, frame reports, screenshots, selected depth data, focused shader inputs and cropped albedo snapshots
Never in it: the game's files (exefs, romfs, aoc), the saves (profile/) and the shaders. The Windows user name in a path
(C:\\Users\\<name>) is replaced with <user>; other names a path holds (a network share's, a folder's) are not. A
https://<words>.trycloudflare.com address, the browser stream's room (whoever has it can take the free seat), is replaced
with https://<hidden>.trycloudflare.com in every file, and Steam's guest link of Remote Play Together with <hidden guest link>:
logs of versions before 0.6.9 held both. Of the environment only
RECOMPLAUNCHER, RECOMPLAUNCHER_VERSION, RECOMPLAUNCHER_MODE, RECOMPLAUNCHER_PAD and the ORBITALS_* settings (but a name
with SECRET, TOKEN, KEY, PASS, AUTH, CRED or COOKIE in it) are written: nothing else of it is the report's business.

Output: the last line on stdout, for the start screen: "done <path of the zip>" (exit 0) or "error <why>" (exit 1).
Usage: python diagzip.py --game DIR --version VERSION [--out DIR] [--captures]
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
CAPTURE_LIMIT = 256 * 1024 * 1024  # uncompressed input; full Vulkan dumps can be nearly a GiB each
CAPTURE_TEXT = ("passes.txt", "images.txt", "occlusion.txt", "oqdraws.txt")
CAPTURE_IMAGES = re.compile(r"pass_\d+_.*_d(?:16|24|32)[a-z0-9_]*\.(?:bin|png)")
CAPTURE_INPUTS = re.compile(r"pass_(\d+)_input\d+_tex\d+_\d+x\d+_\d+_[a-z0-9]+\.bin")
CAPTURE_COMPOSITE = re.compile(r"pass_(\d+)_t0_\d+x\d+_\d+_[a-z0-9]+_tm\.png")
CAPTURE_WALL_DRAWS = re.compile(r"wall_\d+_t3_\d+x\d+_50_bgra8srgb\.png")
TEXT_FILES = ["orbitals.ini", "setup-state.json", "recomplauncher.json", "spirv/failed-setup.tsv"]
# What the setup leaves (tools/prepare/prepare.py): present or not, and their size. Never their content.
LEFT = ["orbitalgame.dll", "orbitalgame.so", "orbitalgame.id", "setup-complete", "setup-state.json", "exefs/main",
        "orbitals.ini", "sm86/instructions.json", "spirv/failed-setup.tsv", "pipeline-cache.bin"]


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
    """Keep reports and focused wall snapshots ahead of general depth images."""
    root = game / "captures"
    sessions = sorted((p for p in root.glob("*") if re.fullmatch(r"\d{8}-\d{6}", p.name)), reverse=True)
    remaining = CAPTURE_LIMIT
    for session in sessions:
        if not session.is_dir() or not session.resolve().is_relative_to(game.resolve()):
            continue
        tables = [session / "captures.tsv"]
        tables.extend(session.glob("flight/*/frames.tsv"))
        dumps = [p for p in sorted(session.glob("dump-*")) if re.fullmatch(r"dump-\d+", p.name) and p.is_dir()]
        tables.extend(dump / name for dump in dumps for name in CAPTURE_TEXT)
        screens = [p for p in sorted(session.glob("cap-*.png")) if re.fullmatch(r"cap-\d+\.png", p.name)]
        wall_draws, inputs, composite, depth = [], [], [], []
        for dump in dumps:
            files = sorted(dump.iterdir())
            focused = set()
            for p in files:
                match = CAPTURE_INPUTS.fullmatch(p.name)
                if match:
                    inputs.append(p)
                    focused.add(match[1])
            for p in files:
                match = CAPTURE_COMPOSITE.fullmatch(p.name)
                if match and match[1] in focused:
                    composite.append(p)
                if CAPTURE_WALL_DRAWS.fullmatch(p.name):
                    wall_draws.append(p)
                if CAPTURE_IMAGES.fullmatch(p.name) and not CAPTURE_INPUTS.fullmatch(p.name):
                    depth.append(p)
        written = omitted = 0
        for p in [*tables, *wall_draws, *screens, *inputs, *composite, *depth]:
            if not p.is_file() or not p.resolve().is_relative_to(session.resolve()):
                continue
            n = p.stat().st_size
            if n > remaining:
                omitted += 1
                continue
            rel = p.relative_to(game).as_posix()
            if p.suffix in {".tsv", ".txt"}:
                z.writestr(rel, hide(p.read_text(encoding="utf-8", errors="replace")))
            else:
                z.write(p, rel)
            remaining -= n
            written += 1
        if written or omitted:
            notes.append(f"captures/{session.name}: {written} files, {omitted} omitted by the {CAPTURE_LIMIT // 2**20} MiB limit.")
            if dumps:
                notes.append("The full Vulkan dumps are in the game's captures folder.")
            return
    notes.append("No frame reports or screenshots in the captures folder.")


def main() -> None:
    sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--game", required=True, type=Path)
    ap.add_argument("--version", default="unknown")
    ap.add_argument("--out", type=Path, help="the folder of the zip (default: <game>/diagnostic)")
    ap.add_argument("--captures", action="store_true", help="include the latest diagnostic capture session")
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
            if a.captures:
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

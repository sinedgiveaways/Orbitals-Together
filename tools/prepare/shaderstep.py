"""The shaders step of prepare.py: the SM86 spec built here from NVIDIA's nvdisasm, then the game's shaders extracted
from the RomFS and translated to SPIR-V; and the step's key. Orbitals' programs come from Unreal's shader libraries
(tools/shaders/iostore.py, decoded by the runtime's --oodle-batch), so they are all translated before the first start
instead of during play.

Why apart: prepare.py holds the order of the steps and their keys; this step drives its own tools. Not run on its own.
"""

import hashlib
import json
import shutil
import sys
from pathlib import Path

from machine import Failed, crt_spec, run, tool_env

ROOT = Path(__file__).resolve().parents[2]  # the repository, or the package's setup/src


def translator_key() -> str:
    """The shader step's key: every file the translation's output depends on (the translator, the decoder, extract.py
    and translate.py), as translate.py's translator_hash minus the spec, which this step builds. With translate.py
    alone, an update that changed only sm86/translate kept the old SPIR-V (#26: 0.1.7's translator fixes and the
    position default never reached a set-up game)."""
    h = hashlib.sha256()
    files = sorted((ROOT / "sm86/translate").rglob("*.py")) + sorted((ROOT / "sm86/decode").rglob("*.py"))
    for f in [*files, *(ROOT / "tools/shaders" / n for n in ("extract.py", "iostore.py", "translate.py"))]:
        h.update(f.read_bytes())
    return h.hexdigest()[:16]


def spec_error(spec: Path) -> str | None:
    """Why the decoder cannot load spec, None when it can (0.25 s). A player's <game>/sm86/instructions.json held a
    slot name with a byte too many ('BuITS_2_75_74_bop' for BITS_2_75_74_bop, 03/12/2026) and every later shader step
    stopped in translate.py with a KeyError; a fresh build of the spec does not have it."""
    sys.path.insert(0, str(ROOT / "sm86/decode"))
    import sass_spec

    try:
        sass_spec.Spec(str(spec))
    except Exception as e:  # noqa: BLE001  a damaged file fails anywhere in the parse (JSON, a missing name...)
        return f"{type(e).__name__}: {e}"
    return None


# prepare.py --nvidia-license: "ask" (orbitals-together --prepare without the launcher's licence tick) stops before
# spec.py downloads NVIDIA's CUDA tools, "accepted" or "" (the start screen's setup, as before) fetches them.
NVIDIA_LICENSE = ""


def sm86_spec(game: Path, work: Path, cc: list[str]) -> Path:
    """The spec translate.py decodes with: a source checkout's own build/sm86, else built once into <game>/sm86, and
    built again when the decoder cannot load the one there."""
    if (ROOT / "build/sm86/instructions.json").is_file():
        return ROOT / "build/sm86/instructions.json"
    spec = game / "sm86/instructions.json"
    if spec.is_file():
        why = spec_error(spec)
        if why is None:
            return spec
        print(f"setup: {spec} cannot be read ({why}): built again", file=sys.stderr)
        shutil.rmtree(game / "sm86", ignore_errors=True)
    if NVIDIA_LICENSE == "ask":  # nothing fetched from NVIDIA until the player agreed (prepare.py --nvidia-license)
        raise Failed("the shader step needs NVIDIA's CUDA tools (nvdisasm, ptxas), downloaded under NVIDIA's licence, "
                     "which was not accepted", code="license")
    crt = crt_spec(game, cc)  # spec.py links a DLL too on Windows: without it, zig builds its libc there (issue #2)
    run(spec_command(game, work, cc, crt))
    why = spec_error(spec)
    if why is not None:
        raise Failed(f"the SM86 spec built in {game / 'sm86'} cannot be read: {why}")
    return spec


def spec_command(game: Path, work: Path, cc: list[str], crt: Path | None) -> list[str]:
    """spec.py's command line; the compiler goes as JSON, whose paths may have spaces (issue #29)."""
    return [sys.executable, str(ROOT / "sm86/spec/spec.py"), "--out", str(game / "sm86"), "--cache",
            str(work / "nvidia"), "--cc", json.dumps(cc), *(["--crt", str(crt)] if crt else [])]  # fmt: skip


# translate.py's verdicts of a compile that failed (COMPILER_VERDICTS there), as opposed to the translator's own
COMPILER_VERDICTS = ("glslc:", "spirv-val:")


def compile_failures(failed: Path) -> str:
    """The programs translate.py's last pass could not compile, from its failed.tsv (reason, programs), as one digest;
    "" when none. Same digest twice in a row: the same programs failed the same way, the translator's doing."""
    if not failed.is_file():
        return ""
    rows = []
    for line in failed.read_text(encoding="utf-8", errors="replace").splitlines():
        why, _, shas = line.partition("\t")
        if why.startswith(COMPILER_VERDICTS):
            rows += [f"{sha}\t{why}" for sha in shas.split()]
    return hashlib.sha256("\n".join(sorted(rows)).encode()).hexdigest()[:16] + f" {len(rows)}" if rows else ""


def shaders(exefs: Path, romfs: Path, game: Path, work: Path, glslc: str, jobs: int, cc: list[str],
            source: str = "agl", exe: Path | None = None) -> str:  # fmt: skip
    """source "iostore": romfs is a folder holding the game's .utoc/.ucas and exe the runtime (its --oodle-batch).
    Returns compile_failures' digest of the programs that did not compile ("" when every translated one did)."""
    spec = sm86_spec(game, work, cc)
    sh = work / "shaders"
    extra: list[str] = []
    if source == "iostore":
        # the programs as the runtime dumps them (<key>.ctl, <key>.code), then translate.py's --dumped path: the same
        # one the runtime's background translation uses, with an empty extraction index
        programs = work / "unreal-programs"
        run([sys.executable, str(ROOT / "tools/shaders/iostore.py"), "programs", str(romfs), "--exe", str(exe),
             "--out", str(programs)])  # fmt: skip
        sh.mkdir(parents=True, exist_ok=True)
        (sh / "index.csv").write_text("sha1,stage,code_bytes,source,program\n")
        extra = ["--dumped", str(programs), "--dumped-only"]
    else:
        run([sys.executable, str(ROOT / "tools/shaders/extract.py"), "--romfs", str(romfs), "--exefs", str(exefs),
             "--out", str(sh)])  # fmt: skip
    while True:
        try:
            run([sys.executable, str(ROOT / "tools/shaders/translate.py"), "--shaders", str(sh), *extra,
                 "--out", str(game / "spirv"), "--glslc", glslc, "--no-validate", "--require-valid", "--progress", "--jobs", str(jobs),
                 "--spec", str(spec)], env=tool_env(glslc), progress_prefix="progress")  # fmt: skip
            break
        except Failed as e:
            # A worker that dies (the system ends it when memory runs out) breaks the whole pool (issue #24,
            # BrokenProcessPool). What is translated stays (translate.py resumes); half the workers need half the memory.
            if "BrokenProcessPool" not in str(e) or jobs == 1:
                raise
            jobs = max(1, jobs // 2)
            print(f"shaders: a worker ended abruptly, again with {jobs} workers", file=sys.stderr)
    for p in (game / "spirv").glob("*.glsl"):  # the runtime reads .spv and .res.json; the GLSL only made them
        p.unlink()
    # the runtime's background translation (gfx_shader_auto.c) writes failed.tsv again for the programs it dumped:
    # the setup's list over every program is kept apart (25/11/2026: the player's copy held only the dump's 4)
    failed = game / "spirv" / "failed.tsv"
    if failed.is_file():
        shutil.copyfile(failed, game / "spirv" / "failed-setup.tsv")
    return compile_failures(failed)

"""Translate every extracted program to SPIR-V offline and report what fails: the shader translator's work list.

Why: shaders are translated before the game runs, never in play. Each program goes SM86 -> GLSL (sm86/translate) ->
SPIR-V (glslc) and is checked by spirv-val; the census groups failures by the instruction class or stage that is not
handled yet, ranked by how many programs each blocks.

Usage: uv run tools/shaders/translate.py [--shaders build/shaders] [--out build/spirv] [--stage ps] [--top N]
                                         [--dumped DIR] [--spec FILE] [--glslc PATH] [--no-validate] [--progress]
Writes <out>/<key>.{glsl,spv,res.json,result} and <out>/failed.tsv (each failure reason with its programs). A program whose GLSL comes out the same as in the last pass keeps its
SPIR-V and result without glslc or spirv-val (glslc is ~75 % of the time: 196 ms a program, 30/10/2026), so after a
translator change only the programs it touched are compiled again; --full compiles everything. The GLSL's sha256 also
goes in <key>.done, so the shortcut holds where the GLSL was deleted after the pass (a player's setup keeps only .spv and
.res.json: before, every translator change in an update compiled all ~11 500 programs again). --dumped also takes the programs a run could not find
(ORBITALS_SPIRV_DUMP=DIR): ones the game builds in play from templates in main, which no extraction can list.
"""

import argparse
import csv
import hashlib
import json
import os
import subprocess
import sys
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "sm86/translate"))
sys.path.insert(0, str(ROOT / "tools/shaders"))

import glsl
from extract import constants, sph_stage, trim
from program import Decoder
from shaderc_lib import Shaderc

GLSLC_STAGE = {"ps": "frag", "vs": "vert", "cs": "comp", "gs": "geom", "task": "task", "mesh": "mesh"}
_dec = None
_shaderc: Shaderc | None = None  # libshaderc in this process when found; else one glslc a program


SPEC = ROOT / "build/sm86/instructions.json"
GLSLC = "glslc"
VALIDATE = True


def init(spec: Path = SPEC, glslc: str = GLSLC, validate: bool = True) -> None:
    """Each worker: the decoder, and the compiler settings of --glslc and --no-validate (workers do not see main's)."""
    global _dec, GLSLC, VALIDATE, _shaderc
    _dec = Decoder(spec)
    GLSLC, VALIDATE = glslc, validate
    _shaderc = Shaderc.near(glslc)


def translator_hash(spec: Path = SPEC) -> str:
    """What a program's result depends on besides the program: the translator, the decoder and its specification.
    A pass with the same hash and an unchanged program reuses <key>.done without decoding or translating (decoding
    was 33 ms a program, ~1 min a pass over 11 561 programs, 31/10/2026)."""
    h = hashlib.sha256()
    files = sorted((ROOT / "sm86/translate").rglob("*.py")) + sorted((ROOT / "sm86/decode").rglob("*.py"))
    for f in [*files, ROOT / "tools/shaders/extract.py", ROOT / "tools/shaders/translate.py"]:
        h.update(f.read_bytes())
    h.update(f"{spec.stat().st_size} {spec.stat().st_mtime_ns}".encode())
    h.update(str(os.environ.get("SM86_SPEC", "0") == "1").encode())  # glsl/core.py SPEC_ON
    return h.hexdigest()


COMPILER_VERDICTS = ("glslc:", "spirv-val:")  # compile_check's failures, as opposed to the translator's


def work(job: tuple[str, str, str, str, bool, str]) -> tuple[str, str]:
    """(sha1, 'ok' or the reason it failed)."""
    sha, stage, shaders, out, full, th = job
    blob = Path(shaders, f"{sha}.code").read_bytes()
    code = trim(blob, stage)  # a no-op on extract.py's output; cuts dumps
    # File name = the key the runtime computes (runtime/gfx/nvn/procs/nvn2.c nvn2_program_key): sha256 of the 0xd8-byte
    # control section and the code as extract.py cut it.
    ctl = Path(shaders, f"{sha}.ctl").read_bytes()
    key = hashlib.sha256(ctl + code).hexdigest()
    done = Path(out, f"{key}.done")
    prev_sum = ""
    if not full and done.exists():
        # "<translator hash>\n<verdict>[\n<GLSL sha256>]": verdicts are one line; files of older passes have no sum
        prev_th, why, prev_sum = (done.read_text().split("\n") + ["", "", ""])[:3]  # an empty file: nothing kept
        # A compiler verdict is not kept: glslc may have failed for the machine's sake (a DLL, memory), and a setup run
        # again after that kept every program failed. The translator's own verdicts (unsupported, error) are its own.
        if prev_th == th and (
            (why == "ok" and spirv_written(Path(out, f"{key}.spv")))
            or (why != "ok" and not why.startswith(COMPILER_VERDICTS))
        ):
            return sha, why
    # the program's own constants (c[1], a BRX's jump table): extract.py's <sha1>.c1, or, for a dumped program (the
    # setup's IoStore programs, the runtime's dumps), where the control section says they are in the untrimmed blob.
    # Without them every pc of a BRX program was a target (07/12/2026: 354 of the 23 432 programs have constants)
    c1p = Path(shaders, f"{sha}.c1")
    c1 = c1p.read_bytes() if c1p.exists() else constants(ctl, blob)
    why, glsl_sum = translate_one(sha, stage, code, key, out, full, ctl, c1, prev_sum)
    done.write_text(f"{th}\n{why}\n{glsl_sum}")
    return sha, why


def translate_one(
    sha: str, stage: str, code: bytes, key: str, out: str, full: bool, ctl: bytes, c1: bytes = b"", prev_sum: str = ""
) -> tuple[str, str]:
    """(verdict, sha256 of the GLSL or "" when there is none)."""
    sph, insns = _dec.program(code, stage)
    try:
        src, refl = glsl.translate(sph, insns, stage, glsl.compute_shape(ctl) if stage == "cs" else None, c1)
    except glsl.Unsupported as e:
        return f"unsupported: {e}", ""
    except (KeyError, ValueError, IndexError) as e:  # a translator bug in one program must not stop the census
        return f"error: {type(e).__name__} {e}", ""
    cs_src = refl.pop("cs_glsl", None)
    gl, spv, res = Path(out, f"{key}.glsl"), Path(out, f"{key}.spv"), Path(out, f"{key}.result")
    if cs_src is not None:   # task/mesh as compute, for devices without mesh shaders
        cs_gl, cs_spv = Path(out, f"{key}.cs.glsl"), Path(out, f"{key}.cs.spv")
        if full or not spirv_written(cs_spv) or not cs_gl.exists() or cs_gl.read_text() != cs_src:
            cs_gl.write_text(cs_src)
            cs_why = compile_check(cs_gl, cs_spv, "cs")
            if cs_why != "ok":
                cs_spv.unlink(missing_ok=True)
                Path(out, f"{key}.cs.result").write_text(cs_why)
    # The reflection first: a change that touches only it (the written flag of storage buffers, 01/11/2026) leaves the
    # GLSL as it was, and the shortcut below kept the old file.
    Path(out, f"{key}.res.json").write_text(json.dumps(refl, indent=1))
    glsl_sum = hashlib.sha256(src.encode()).hexdigest()
    same = prev_sum == glsl_sum or (gl.exists() and gl.read_text() == src)
    if not full and res.exists() and spirv_written(spv) and same:
        return res.read_text(), glsl_sum  # same GLSL as the last pass: same SPIR-V and verdict
    res.unlink(missing_ok=True)  # until this pass has a verdict
    gl.write_text(src)
    why = compile_check(gl, spv, refl["stage"])
    res.write_text(why)
    return why, glsl_sum


def spirv_written(spv: Path) -> bool:
    """A SPIR-V module is there: the magic number, little endian, and at least its 5-word header."""
    try:
        with spv.open("rb") as f:
            head = f.read(20)
    except OSError:
        return False
    return len(head) == 20 and head[:4] == b"\x03\x02\x23\x07"


# GLSL from this size on is compiled by a glslc of its own, not by libshaderc in the worker: a crash of SPIRV-Tools'
# optimizer in the library is an OSError (Windows) or a dead worker (Linux) that ends the whole setup. With a scalar
# per flag (ea35b02), 4 of the 13 compute programs of 1.5 to 2.9 MiB of GLSL read address 0x30 in libSPIRV-Tools-opt
# (shaderc 2026.4, Linux and the player's Windows setup, issue #25, 10/12/2026) and 9 stopped at "ID overflow". The
# flag array of 34e32c5 compiles all of them with -O; this stays for the next form the optimizer cannot take. 43
# programs are this large; the largest -O compile takes 56 s (10/12/2026).
ISOLATE_BYTES = 1 << 20
GLSLC_TIMEOUT = 900  # s


def run_glslc(gl: Path, spv: Path, stage: str, opt: str) -> str:
    """An empty string, or glslc's error text, a crash or a timeout included."""
    try:
        r = subprocess.run([GLSLC, "--target-env=vulkan1.3", f"-fshader-stage={GLSLC_STAGE[stage]}", opt, str(gl),
                            "-o", str(spv)], capture_output=True, text=True, check=False,
                           timeout=GLSLC_TIMEOUT)  # fmt: skip
    except subprocess.TimeoutExpired:
        return f"error: timed out after {GLSLC_TIMEOUT} s"
    if not r.returncode:
        return ""
    if r.returncode != 1:  # glslc exits 1 on its errors; a crash is a signal (-11) or 0xC0000005 on Windows
        return f"error: glslc crashed (exit code {r.returncode}) {r.stderr.strip()[-200:]}"
    return r.stderr.strip() or f"error: exited with code {r.returncode} and no message"


def optimizer_failed(err: str) -> bool:
    """The GLSL compiled and only the optimizer gave up or crashed: the same program without -O is valid SPIR-V (the
    13 programs above compile with -O0), and the driver optimizes it anyway. A GLSL error is the translator's."""
    return "failed to optimize" in err or "exited with code" in err or "crashed" in err or "timed out" in err


def compile_check(gl: Path, spv: Path, stage: str) -> str:
    """'ok' or why glslc or spirv-val refused the GLSL. A compile counts by its exit code and by the module it wrote, not
    by its messages: a glslc that exits in error without a word on stderr (simulated under Wine, 04/12/2026) passed as
    valid with no .spv, and the setup said the game was ready."""
    spv.unlink(missing_ok=True)   # an older pass's file must not stand for this one
    src = gl.read_text()
    if _shaderc and len(src) < ISOLATE_BYTES:
        try:
            code, err = _shaderc.compile(src, stage, str(gl))
        except OSError as e:  # Windows: an access violation in the library comes back as an OSError
            code, err = b"", f"error: libshaderc crashed ({e})"
        if code:
            spv.write_bytes(code)
    else:
        err = run_glslc(gl, spv, stage, "-O")
    if err and optimizer_failed(err):
        spv.unlink(missing_ok=True)
        first = err.strip().splitlines()[-1][:120]
        if not run_glslc(gl, spv, stage, "-O0"):
            print(f"translate: {gl.stem} compiled without optimization, the optimizer failed: {first}",
                  file=sys.stderr, flush=True)  # fmt: skip
            err = ""
    if err:
        spv.unlink(missing_ok=True)
        first = next((ln for ln in err.splitlines() if "error" in ln), err.strip()[:120])
        return f"glslc: {first.split(': ', 2)[-1][:100]}"
    if not spirv_written(spv):
        spv.unlink(missing_ok=True)
        return "glslc: no SPIR-V module written"
    if not VALIDATE:
        return "ok"
    v = subprocess.run(
        ["spirv-val", "--target-env", "vulkan1.3", str(spv)], capture_output=True, text=True, check=False
    )
    return "ok" if not v.returncode else f"spirv-val: {v.stderr.strip()[:100]}"


def write_mesh_cs_vs(out: Path) -> None:
    """The vertex shader of task/mesh as compute (glsl.head.MESH_CS_VS), as a prepared shader under its fixed key."""
    from glsl.head import MESH_CS_VS, MESH_CS_VS_KEY

    gl, spv = Path(out, f"{MESH_CS_VS_KEY}.glsl"), Path(out, f"{MESH_CS_VS_KEY}.spv")
    if spirv_written(spv) and gl.exists() and gl.read_text() == MESH_CS_VS:
        return
    gl.write_text(MESH_CS_VS)
    refl = {"stage": "vs", "cbufs": [], "sbufs": [], "textures": [], "images": [], "spec": []}
    Path(out, f"{MESH_CS_VS_KEY}.res.json").write_text(json.dumps(refl, indent=1))
    why = compile_check(gl, spv, "vs")
    if why != "ok":
        raise SystemExit(f"mesh-as-compute vertex shader: {why}")


def main() -> None:
    global GLSLC, VALIDATE
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--shaders", type=Path, default=ROOT / "build/shaders")
    ap.add_argument("--out", type=Path, default=ROOT / "build/spirv")
    ap.add_argument("--stage", help="only this stage (ps, vs, cs...)")
    ap.add_argument("--task-mesh", action="store_true",
                    help="only the task and mesh programs (control+0x56: 6, 7), which the index lists as vs or tes?")
    ap.add_argument("--top", type=int, default=25)
    ap.add_argument(
        "--sample",
        type=int,
        default=0,
        help="only N programs spread over the list: a quick check of a change that touches every program",
    )
    ap.add_argument("--dumped-only", action="store_true", help="with --dumped: only those programs")
    ap.add_argument("--full", action="store_true", help="compile every program, also those whose GLSL is unchanged")
    ap.add_argument("--dumped", type=Path, help="also the <key>.{ctl,code} a run dumped (ORBITALS_SPIRV_DUMP)")
    ap.add_argument("--spec", type=Path, default=SPEC, help="the SM86 spec (sm86/spec/spec.py)")
    ap.add_argument("--glslc", default=GLSLC, help="the glslc to run (the player's setup ships its own)")
    ap.add_argument("--no-validate", action="store_true", help="no spirv-val: the player's setup ships none")
    ap.add_argument("--require-valid", action="store_true",
                    help="exit 1 when no program gives valid SPIR-V (the setup's shader step)")
    ap.add_argument("--progress", action="store_true", help="a line 'progress <done> <total>' every 100 programs")
    # Half the logical processors: the largest programs go first and glslc -O takes up to 0.75 GB on one of them with
    # the specialization constants (5.4 s); one per processor ended in the job's OOM at 6.7 GB (01/11/2026).
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2), help="parallel translations")
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    with (args.shaders / "index.csv").open() as f:
        rows = [r for r in csv.DictReader(f) if not args.stage or r["stage"] == args.stage]
    if args.task_mesh:
        rows = [r for r in rows if (args.shaders / f"{r['sha1']}.ctl").read_bytes()[0x56] in (6, 7)]
    rows.sort(key=lambda r: -int(r["code_bytes"]))  # largest first: no long tail on one core at the end
    if args.sample and args.sample < len(rows):
        rows = rows[:: len(rows) // args.sample][: args.sample]
    th = translator_hash(args.spec)
    jobs = (
        []
        if args.dumped_only
        else [(r["sha1"], r["stage"], str(args.shaders), str(args.out), args.full, th) for r in rows]
    )
    for code in sorted(args.dumped.glob("*.code")) if args.dumped else ():
        stage = sph_stage(code.read_bytes()) or "cs"
        if not args.stage or stage == args.stage:
            jobs.append((code.stem, stage, str(args.dumped), str(args.out), args.full, th))
    # main compiles this one itself: it needs --glslc and --no-validate too, or the player's setup, which has neither
    # glslc nor spirv-val on PATH, fails here (Windows, v0.1.2 before release, 09/11/2026)
    init(args.spec, args.glslc, not args.no_validate)
    write_mesh_cs_vs(args.out)
    results = Counter()
    failed: dict[str, list[str]] = {}
    init_args = (args.spec, args.glslc, not args.no_validate)
    with ProcessPoolExecutor(args.jobs, initializer=init, initargs=init_args) as pool:
        for n, (sha, why) in enumerate(pool.map(work, jobs), 1):
            if args.progress and (n % 100 == 0 or n == len(jobs)):
                print(f"progress {n} {len(jobs)}", flush=True)
            results[why] += 1
            if why != "ok":
                failed.setdefault(why, []).append(sha)
    # The work list per reason, for the next translator change: <out>/failed.tsv (reason, programs).
    with (args.out / "failed.tsv").open("w") as f:
        for why, shas in sorted(failed.items(), key=lambda x: -len(x[1])):
            f.write(f"{why}\t{' '.join(shas)}\n")
    ok = results.pop("ok", 0)
    print(f"{len(jobs)} programs: {ok} valid SPIR-V ({ok / max(1, len(jobs)):.1%})")
    for why, n in results.most_common(args.top):
        print(f"{n:>6}  {why}")
    # Exit 0 with no valid program let the setup say the game was ready (a compile failure for each program, 0.5.0 too).
    # Fails when the compiler made nothing of what it was given (any caller), and with --require-valid when nothing at
    # all is valid, an empty batch included (an extraction that found no shader); the runtime's background translation
    # of a few dumped programs may have only unsupported ones.
    compiled = sum(n for why, n in results.items() if why.startswith(COMPILER_VERDICTS))
    if not jobs and args.require_valid:
        sys.exit("no valid SPIR-V: no program to translate (the extraction found no shader)")
    if jobs and not ok and (compiled or args.require_valid):
        sys.exit(f"no valid SPIR-V: {compiled} of {len(jobs)} programs failed to compile, the others to translate")


if __name__ == "__main__":
    main()

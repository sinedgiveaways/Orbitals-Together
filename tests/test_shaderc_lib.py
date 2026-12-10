"""The setup's compiler survives a shaderc that crashes or hangs, and the pass names the program instead.

Why: the player's setup died 2 200 programs into a pass on one GLSL's access violation inside
shaderc_compile_into_spv, with a program before it spinning past the setup's 2-minute watchdog (issue #25, 10/12/2026).
Isolated runs the library in a child per translate.py worker: a dead or stuck child costs one verdict and is restarted.
The protocol is tested against stand-in children here; no libshaderc is needed.
Usage: uv run pytest tests/test_shaderc_lib.py
"""

import sys
import textwrap
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/shaders"))
from shaderc_lib import Isolated  # noqa: E402

SPV = b"\x03\x02\x23\x07" + b"spir-v"

# The stand-in child's reply per request: what 0 is an ok compile, 1 a compiler error, 2 dies before the reply,
# 3 never replies; n counts the requests it has seen.
REPLY = """
if what == 2:
    os._exit(2)
if what == 3:
    while True:
        time.sleep(1)
payload = b"S" + SPV if what == 0 else b"E" + f"error: stand-in says no ({n})".encode()
out = sys.stdout.buffer
out.write(struct.pack("<Q", len(payload)) + payload)
out.flush()
"""


def standin(tmp_path: Path, body: str) -> list[str]:
    """A child process whose behaviour per request the test scripts (argv takes shaderc_lib's place)."""
    script = tmp_path / "standin.py"
    script.write_text(
        textwrap.dedent(
            f"""
            import os, struct, sys, time
            SPV = {SPV!r}
            n = 0
            while True:
                head = sys.stdin.buffer.readline()
                if not head:
                    break
                kind, size, name = head.decode().split(" ", 2)
                src = sys.stdin.buffer.read(int(size))
                n += 1
                what = 0
                {body}
{textwrap.indent(REPLY, " " * 16)}            """
        )
    )
    return [sys.executable, str(script)]


@pytest.fixture
def isolated(tmp_path: Path) -> Isolated:
    return Isolated("unused.dll", argv=standin(tmp_path, ""), timeout=5.0)


def test_a_compile_comes_back_with_its_spirv(isolated: Isolated) -> None:
    spv, err = isolated.compile("void main() {}", "ps", "a b.glsl")   # a name with spaces, as an install path has
    assert err == "" and spv == SPV and isolated.compiled == 1


def test_a_compiler_error_is_the_verdict(tmp_path: Path) -> None:
    iso = Isolated("unused.dll", argv=standin(tmp_path, "what = 1"), timeout=5.0)
    spv, err = iso.compile("void main() {}", "ps", "b.glsl")
    assert spv == b"" and "error: stand-in says no (1)" in err and iso.compiled == 1


def test_a_crashing_compile_marks_its_program_and_the_next_one_passes(tmp_path: Path) -> None:
    # the third request kills the child before its reply, as one program's GLSL killed shaderc in the pass
    iso = Isolated("unused.dll", argv=standin(tmp_path, "what = 2 if n == 3 else 0"), timeout=5.0)
    assert iso.compile("a", "ps", "1.glsl")[0] == SPV
    assert iso.compile("b", "ps", "2.glsl")[0] == SPV
    spv, err = iso.compile("c", "ps", "3.glsl")
    assert spv == b"" and "the compiler crashed" in err
    assert iso.compile("d", "ps", "4.glsl") == (SPV, "")   # the restarted child carries on


def test_a_hanging_compile_is_killed_at_the_timeout_and_the_pass_carries_on(tmp_path: Path) -> None:
    iso = Isolated("unused.dll", argv=standin(tmp_path, "what = 3 if n == 2 else 0"), timeout=1.0)
    assert iso.compile("a", "ps", "1.glsl")[0] == SPV
    spv, err = iso.compile("b", "ps", "2.glsl")
    assert spv == b"" and "did not answer within 1 s" in err
    assert iso.compile("c", "ps", "3.glsl") == (SPV, "")


def test_a_child_that_never_lives_is_a_broken_environment_not_23_000_verdicts(tmp_path: Path) -> None:
    iso = Isolated("unused.dll", argv=standin(tmp_path, "what = 2"), timeout=5.0)
    with pytest.raises(SystemExit, match="the library is broken"):
        for i in range(3):
            iso.compile("a", "ps", f"{i}.glsl")


def test_the_real_child_stands_up_when_libshaderc_is_there(tmp_path: Path) -> None:
    # the protocol end to end with the actual child code, when this machine has the library
    import shaderc_lib

    lib_path = shaderc_lib.find("glslc")
    if not lib_path:
        pytest.skip("no libshaderc on this machine")
    iso = Isolated(lib_path, timeout=30.0)
    spv, err = iso.compile("void main() { gl_FragColor = vec4(1.0); }", "ps", "t.glsl")
    assert err == "" and spv[:4] == SPV[:4]

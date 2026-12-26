"""internet/game-peer.cjs, the Internet LAN helper, end to end on this machine (internet/tests/README.md): two real
helpers paired through the launcher's protocol (run_ui.cjs: a wrong response first), and through the public games
(run_public.cjs: a host lists its game with a name and a password on a Nostr relay on loopback, a player of the same
version picks it, a wrong password is refused, the right one joins, a player of another version sees nothing, the game
leaves the list once paired). Each helper then starts the guest fixture (the runtime's real socket overrides) as the
game.

Needs Node, a C compiler and node-datachannel 0.33.7 with @noble/curves 1.9.7 (ORBITALS_TEST_NODE_PATH points Node at
them, as the CI's npm install does): skipped without them. Linux only (the fixture's POSIX sockets).
Usage: uv run pytest tests/test_internet_helper.py
"""

import os
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "internet/tests"


@pytest.fixture(scope="module")
def env() -> dict:
    node, cc = shutil.which("node"), shutil.which("cc")
    if os.name == "nt" or not node or not cc:
        pytest.skip("Linux with Node and a C compiler")
    env = {**os.environ}
    if os.environ.get("ORBITALS_TEST_NODE_PATH"):
        env["NODE_PATH"] = os.environ["ORBITALS_TEST_NODE_PATH"]
    probe = subprocess.run([node, "-e", "require('node-datachannel');require('@noble/curves/secp256k1')"], env=env,
                           capture_output=True, check=False)  # fmt: skip
    if probe.returncode:
        pytest.skip("node-datachannel or @noble/curves is not installed")
    obj = TESTS / "session.o"
    subprocess.run([cc, "-O2", "-D_WIN32", f"-I{TESTS / 'stubs'}", "-c", str(ROOT / "runtime/sdk/ov/ov_lansession.c"),
                    "-o", str(obj)], check=True)  # fmt: skip
    subprocess.run([cc, "-O2", "-D_GNU_SOURCE", "-pthread", f"-I{TESTS / 'stubs'}", str(TESTS / "guest.c"), str(obj),
                    "-o", str(TESTS / "guest-runtime")], check=True)  # fmt: skip
    return env


@pytest.mark.parametrize("script", ["run_ui.cjs", "run_public.cjs"])
def test_two_helpers_pair_and_start_the_game(env: dict, script: str) -> None:
    done = subprocess.run(["node", str(TESTS / script)], env=env, capture_output=True, text=True, timeout=120,
                          check=False)  # fmt: skip
    assert done.returncode == 0, done.stdout[-2000:] + done.stderr[-2000:]
    assert ("public games pass" if script == "run_public.cjs" else "UI protocol pass") in done.stdout

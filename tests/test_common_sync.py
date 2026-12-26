"""tools/common/sync.py: the files shared with MKW Together (sinedgiveaways/bibliotheque-commune) are checked
against their lock with no access to the library: this repository's copies match it, and a copy changed by hand or
missing fails, naming the file; CRLF line ends (a Windows checkout) are no change. A sync from a library checkout copies each file of its common.json to its place and
writes the lock with the library's commit; a library with uncommitted changes is refused.

Why: the copies are the library's; a fix made only here would be lost at the next sync and missing in the other project.
Usage: uv run pytest tests/test_common_sync.py
"""

import importlib.util
import json
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]


def load(root: Path):
    spec = importlib.util.spec_from_file_location("sync", root / "tools/common/sync.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.ROOT, mod.LOCK = root, root / "tools/common/common.lock.json"
    return mod


def test_this_repositorys_copies_match_the_lock(capsys: pytest.CaptureFixture[str]) -> None:
    assert load(ROOT).check() == 0
    assert "shared files match the library" in capsys.readouterr().out


@pytest.fixture
def project(tmp_path: Path) -> Path:
    root = tmp_path / "project"
    (root / "tools/common").mkdir(parents=True)
    shutil.copy2(ROOT / "tools/common/sync.py", root / "tools/common/sync.py")
    return root


@pytest.fixture
def library(tmp_path: Path) -> Path:
    if not shutil.which("git"):
        pytest.skip("no git")
    lib = tmp_path / "lib"
    (lib / "launcher").mkdir(parents=True)
    (lib / "launcher/a.cpp").write_text("// a\n", encoding="utf-8")
    (lib / "common.json").write_text(json.dumps({"launcher/a.cpp": "runtime/ui/launcher/a.cpp"}), encoding="utf-8")
    git = ["git", "-C", str(lib), "-c", "user.name=t", "-c", "user.email=t@t"]
    subprocess.run([*git, "init", "-q"], check=True)
    subprocess.run([*git, "add", "."], check=True)
    subprocess.run([*git, "commit", "-qm", "a"], check=True)
    return lib


def test_a_sync_copies_and_locks_then_a_hand_edit_fails(project: Path, library: Path, capsys) -> None:
    sync = load(project)
    sync.sync(library)
    assert (project / "runtime/ui/launcher/a.cpp").read_text(encoding="utf-8") == "// a\n"
    lock = json.loads((project / "tools/common/common.lock.json").read_text(encoding="utf-8"))
    head = subprocess.run(["git", "-C", str(library), "rev-parse", "HEAD"], capture_output=True, text=True).stdout
    assert lock["commit"] == head.strip() and list(lock["files"]) == ["runtime/ui/launcher/a.cpp"]
    assert sync.check() == 0
    (project / "runtime/ui/launcher/a.cpp").write_bytes(b"// a\r\n")  # a Windows checkout: the same file
    assert sync.check() == 0
    (project / "runtime/ui/launcher/a.cpp").write_text("// a, fixed here\n", encoding="utf-8")
    assert sync.check() == 1
    assert "runtime/ui/launcher/a.cpp: changed here, not in the library" in capsys.readouterr().out
    (project / "runtime/ui/launcher/a.cpp").unlink()
    assert sync.check() == 1
    assert "runtime/ui/launcher/a.cpp: missing" in capsys.readouterr().out


def test_a_library_with_uncommitted_changes_is_refused(project: Path, library: Path) -> None:
    (library / "launcher/a.cpp").write_text("// not committed\n", encoding="utf-8")
    with pytest.raises(SystemExit, match="uncommitted"):
        load(project).sync(library)

"""tools/prepare/update.py's test channel: which release a build is offered (pick), and that the key never shows.

Why: a wrong pick would put a player on an older build, or offer the same build again at every start.
Run: uv run pytest tests/test_update_channel.py
"""

import importlib.util
import io
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("update", ROOT / "tools/prepare/update.py")
update = importlib.util.module_from_spec(spec)
spec.loader.exec_module(update)


def final(tag, day):
    return {"tag_name": tag, "published_at": f"2026-12-{day:02d}T10:00:00Z"}


def tbuild(sha, day):
    return {
        "tag_name": f"{update.TEST_PREFIX}{sha}",
        "published_at": f"2026-12-{day:02d}T10:00:00Z",
        "created_at": "2026-12-16T21:43:14Z",
    }


def name(rel):
    return rel["tag_name"] if rel else None


def test_final_release_gets_a_newer_test_build():
    assert name(update.pick("0.7.0", final("v0.7.0", 22), [tbuild("aaaaaaa", 23)])) == update.TEST_PREFIX + "aaaaaaa"


def test_final_release_does_not_get_an_older_test_build():
    assert name(update.pick("0.7.0", final("v0.7.0", 22), [tbuild("aaaaaaa", 21)])) is None


def test_test_build_is_not_offered_itself():
    assert name(update.pick("0.7.0-7-gaaaaaaa", final("v0.7.0", 22), [tbuild("aaaaaaa", 23)])) is None


def test_test_build_gets_the_next_test_build():
    tests = [tbuild("bbbbbbb", 24), tbuild("aaaaaaa", 23)]
    assert name(update.pick("0.7.0-7-gaaaaaaa", final("v0.7.0", 22), tests)) == update.TEST_PREFIX + "bbbbbbb"


def test_test_build_does_not_go_back_to_an_older_one():
    tests = [tbuild("bbbbbbb", 23), tbuild("aaaaaaa", 24)]  # newest first: aaaaaaa (this build) is the newest
    tests.sort(key=lambda t: t["published_at"], reverse=True)
    assert name(update.pick("0.7.0-7-gaaaaaaa", final("v0.7.0", 22), tests)) is None


def test_test_build_gets_a_newer_final_release():
    assert name(update.pick("0.7.0-7-gaaaaaaa", final("v0.7.1", 25), [tbuild("aaaaaaa", 23)])) == "v0.7.1"


def test_the_one_published_last_wins():
    assert name(update.pick("0.7.0", final("v0.7.1", 25), [tbuild("bbbbbbb", 26)])) == update.TEST_PREFIX + "bbbbbbb"
    assert name(update.pick("0.7.0", final("v0.7.1", 27), [tbuild("bbbbbbb", 26)])) == "v0.7.1"


def test_no_test_builds_is_the_final_channel():
    assert name(update.pick("0.6.20", final("v0.7.0", 22), [])) == "v0.7.0"
    assert name(update.pick("0.7.0", final("v0.7.0", 22), [])) is None


def test_build_not_published_gets_the_newest_test_build():
    assert name(update.pick("0.7.0-9-gccccccc", final("v0.7.0", 22), [tbuild("aaaaaaa", 23)])) == update.TEST_PREFIX + "aaaaaaa"


def test_key_comes_from_stdin_and_is_not_printed(monkeypatch, capsys):
    monkeypatch.setattr(sys, "stdin", io.StringIO("github_pat_SECRET\n"))
    assert update.read_key() == "github_pat_SECRET"
    assert "SECRET" not in capsys.readouterr().out


def test_only_this_games_test_builds_count():
    # Together-analysis holds the three games' test builds: another game's, or the old unprefixed names, are not ours
    assert update.TEST_REPO == "sinedgiveaways/Together-analysis" and update.TEST_PREFIX == "orbitals-test-"
    for other in ("mkw-test-aaaaaaa", "tennis-test-aaaaaaa", "test-aaaaaaa"):
        assert not other.startswith(update.TEST_PREFIX)

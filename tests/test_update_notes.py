"""update.py notes_summary: the launcher's short "what it changes" from a release's notes (tools/build/notes.py layout).
Run: uv run pytest tests/test_update_notes.py"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/prepare"))
import update  # noqa: E402

BODY = """A **summary** line one
and line two.

## Changes

- **Title one** (detail): a long explanation that goes on.
  It continues here.
  - a nested item, not listed
- A change with no title. And a second sentence.

## Tested before publishing

- not a change
"""


def test_summary_and_changes():
    assert update.notes_summary(BODY).split("\\n") == [
        "A summary line one and line two.",
        "- Title one",
        "- A change with no title.",
    ]


def test_one_line_and_empty():
    assert update.notes_summary("Test build 0.7.3-5, branch x, commit abc, run https://y") == "Test build 0.7.3-5, branch x"
    assert update.notes_summary("") == ""
    assert update.notes_summary(None) == ""


def test_length_capped_and_single_line():
    out = update.notes_summary("word " * 2000)
    assert len(out) <= update.NOTES_MAX and "\n" not in out

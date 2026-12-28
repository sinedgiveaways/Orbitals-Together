"""The start screen's update: the latest published release on GitHub, its package for this system downloaded and
checked, and the files the update left behind removed. Run with the package's Python by
runtime/ui/launcher/launcher_update.cpp; the launcher swaps the files itself once this has exited, then runs prepare.py
again without --source (only the steps whose key changed).

Why: players kept reporting from old versions (#28 from 0.1.2-12) and an update by hand means unpacking and preparing
again. The offer at start follows hookshot's host/hos_update.c (GPL-3.0, idea only): a few seconds at most, nothing
offline. Only published releases count (releases/latest: never drafts or prereleases).

The test channel (--channel test, the start screen's Test builds option): the maintainer's test builds as well, published
by .github/workflows/publish-test.yml as releases orbitals-test-<commit> of the private repository
sinedgiveaways/Together-analysis, shared with MKW Together and Mario Tennis Fever Together (their mkw-test- and
tennis-test- builds are never offered here; before 28/12/2026: test-<commit> of sinedgiveaways/orbitals-analysis).
The key (a GitHub token that reads that repository) comes on stdin, one line, never on the command line, in the
environment or in an output line. A test build is offered when it is the newest test build, is not this build, and is
newer than this build when that is known (the test release of this build's commit, else the final release of its
version); a final release when its version is higher, as without the channel. Of the two, the one published last.
Why: each test build had to be fetched by hand from a CI artifact, which needs a GitHub login (22/12/2026).

Output: one event per line on stdout, as prepare.py's:
  check  "update <tag> <bytes>" when the latest release is newer than --version, "latest" when not; with --channel test
         first "testkey ok|refused|missing"; after "update", "notes <text>": what the release changes, from its notes
         (the summary paragraph, then each change's title or first sentence; "\n" between lines, markup removed)
  fetch  "progress <done> <total>", then "ready <path>": the AppImage (Linux) or the package's top folder (Windows)
  clean  "cleaned <n>"
  any    "error <command> <message>"
Exit codes: 0 done, 1 failed.

Usage: python -I update.py check --version VER [--os linux|windows] [--channel test]   (the key on stdin)
       python -I update.py fetch --tag TAG --dest DIR [--os linux|windows] [--channel test]
       python -I update.py clean --game DIR
ORBITALS_UPDATE_REPO=owner/name (default sinedgiveaways/Orbitals-Together, where the final builds are published) and ORBITALS_UPDATE_AS=<version> (compare as that version: a
test) change what is asked.
"""

import argparse
import hashlib
import json
import os
import platform
import re
import shutil
import ssl
import sys
import time
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

# never offer the earlier project's releases as an update of this package
REPO = os.environ.get("ORBITALS_UPDATE_REPO") or "sinedgiveaways/Orbitals-Together"
TEST_REPO = "sinedgiveaways/Together-analysis"  # private: the key reads it (publish-test.yml writes it)
TEST_PREFIX = "orbitals-test-"   # this game's test builds there (publish-test.yml TEST_PREFIX)
CHECK_TIMEOUT = 5  # s: the start screen waits for nothing, but a hung request should not linger
FETCH_TIMEOUT = 30
ASSET_SUFFIX = {  # tools/build/release.py's names
    "linux": "-x86_64.AppImage",
    "linux-aarch64": "-aarch64.AppImage",
    "windows": "-windows-x64.zip",
}
CLEAN_WAIT = 20  # s
OLD_SUFFIX = ".old"  # what the launcher renames the replaced files to (Windows: a running exe cannot be removed)


def emit(*words: object) -> None:
    print(*words, flush=True)


def ca_file() -> str | None:
    """pip's bundled CA file when the system's store is empty to this Python, else None (python-build-standalone
    ships no certifi; a minimal Linux running the AppImage may have no /etc/ssl, and NixOS keeps its bundle where this
    OpenSSL does not look, issue #102)."""
    if os.environ.get("SSL_CERT_FILE") or ssl.create_default_context().cert_store_stats().get("x509_ca"):
        return None
    for pat in (
        "lib*/python3*/site-packages/pip/_vendor/certifi/cacert.pem",
        "Lib/site-packages/pip/_vendor/certifi/cacert.pem",
    ):
        for pem in Path(sys.prefix).glob(pat):
            return str(pem)
    return None


def ssl_context() -> ssl.SSLContext:
    """The system's CA store; else pip's bundled one (ca_file)."""
    return ssl.create_default_context(cafile=ca_file())


def get(
    url: str, timeout: int, token: str = "", accept: str = "application/vnd.github+json"
) -> urllib.request.addinfourl:
    req = urllib.request.Request(url, headers={"User-Agent": "orbitals-together-launcher", "Accept": accept})
    if token:  # not carried over a redirect: a private asset's download goes on to a signed address on another host
        req.add_unredirected_header("Authorization", f"Bearer {token}")
    return urllib.request.urlopen(req, timeout=timeout, context=ssl_context())


def version_key(v: str) -> tuple[int, int, int] | None:
    """(major, minor, patch) of a tag or of rt_port_version ("0.1.2-12-g1c15097" counts as 0.1.2); None for "dev"."""
    m = re.match(r"v?(\d+)\.(\d+)\.(\d+)", v)
    return (int(m[1]), int(m[2]), int(m[3])) if m else None


def package(rel: dict, os_name: str) -> dict | None:
    for a in rel.get("assets", []):
        if a["name"].endswith(ASSET_SUFFIX[os_name]):
            return a
    return None


NOTES_MAX = 3000  # the launcher's buffer (launcher_update.h UpdateState.notes)


def notes_summary(body: str) -> str:
    """What a release changes, short, for the launcher's offer: the paragraph before the first heading, then each
    top-level item under "## Changes" (tools/build/notes.py's layout) by its bold title, else its first sentence; a test
    build's one line as it is.
    Markdown's ** and ` go, lines are joined with a literal \\n so the event stays one line."""
    text = (body or "").replace("\r", "")
    if text.startswith("Test build ") and "\n" not in text.strip():   # publish-test.yml's line: its build and branch
        text = ", ".join(text.split(", ")[:2])
    head, _, rest = text.partition("\n## ")
    lines = [" ".join(head.split())] if head.strip() else []
    if rest.startswith("Changes"):
        section = rest.split("\n## ", 1)[0]
        items, cur = [], None
        for ln in section.splitlines()[1:]:
            if ln.startswith("- "):
                cur = [ln[2:]]
                items.append(cur)
            elif cur is not None and ln.startswith("  ") and not ln.lstrip().startswith("- "):
                cur.append(ln.strip())
        for it in items:
            item = " ".join(" ".join(it).split())
            if item.startswith("**") and "**" in item[2:]:
                first = item[2 : item.index("**", 2)]   # the change's own title
            else:
                end = item.find(". ")
                first = item if end < 0 else item[: end + 1]
            lines.append("- " + (first if len(first) <= 160 else first[:157].rstrip() + "..."))
    out = "\\n".join(lines).replace("**", "").replace("`", "")
    return out if len(out) <= NOTES_MAX else out[: NOTES_MAX - 3] + "..."


def emit_offer(rel: dict, os_name: str) -> None:
    emit("update", rel["tag_name"], package(rel, os_name)["size"])
    notes = notes_summary(rel.get("body", ""))
    if notes:
        emit("notes", notes)


def latest_release() -> dict:
    with get(f"https://api.github.com/repos/{REPO}/releases/latest", CHECK_TIMEOUT) as r:
        rel = json.load(r)
    if rel.get("draft") or rel.get("prerelease"):
        raise ValueError("the latest release is not a published one")
    return rel


def latest_asset(os_name: str) -> tuple[str, dict]:
    rel = latest_release()
    a = package(rel, os_name)
    if not a:
        raise ValueError(f"release {rel['tag_name']} has no package for {os_name}")
    return rel["tag_name"], a


def read_key() -> str:
    """The test builds key, the first line of stdin (the launcher writes it and closes the pipe)."""
    try:
        return sys.stdin.readline().strip()
    except OSError, ValueError:
        return ""


def test_releases(token: str, os_name: str) -> list[dict]:
    """The test builds with a package for this system, newest first. HTTPError 401/403/404: the key is refused."""
    with get(f"https://api.github.com/repos/{TEST_REPO}/releases?per_page=30", CHECK_TIMEOUT, token) as r:
        rels = json.load(r)
    rels = [x for x in rels if x["tag_name"].startswith(TEST_PREFIX) and not x.get("draft") and package(x, os_name)]
    # published_at: a release's created_at is its tag's commit date, the same for every test build (22/12/2026)
    return sorted(rels, key=lambda x: x["published_at"], reverse=True)


def own_commit(version: str) -> str | None:
    """The commit of a build between tags ("0.7.0-7-g97d48cd": 97d48cd); None for a tagged release or "dev"."""
    m = re.search(r"-g([0-9a-f]{7,40})(?:-dirty)?$", version)
    return m[1] if m else None


def same_commit(tag: str, sha: str | None) -> bool:
    t = tag[len(TEST_PREFIX) :]
    return bool(sha and t and (sha.startswith(t) or t.startswith(sha)))


def pick(version: str, final: dict | None, tests: list[dict]) -> dict | None:
    """The release to offer to a build of version, of the final one and the test ones (newest first); None: none.
    Dates are GitHub's ISO 8601 UTC strings, which compare as text."""
    current, sha = version_key(version), own_commit(version)
    offers = []
    if final and current and (fk := version_key(final["tag_name"])) and fk > current:
        offers.append((final["published_at"], final))
    if tests and not same_commit(tests[0]["tag_name"], sha):
        mine = next((t["published_at"] for t in tests if same_commit(t["tag_name"], sha)), None)
        if mine is None and final and not sha and version_key(final["tag_name"]) == current:
            mine = final["published_at"]  # this build is that final release
        if mine is None or tests[0]["published_at"] > mine:
            offers.append((tests[0]["published_at"], tests[0]))
    return max(offers, key=lambda o: o[0])[1] if offers else None


def check(args: argparse.Namespace) -> None:
    version = os.environ.get("ORBITALS_UPDATE_AS") or args.version
    if args.channel != "test":
        current = version_key(version)
        rel = latest_release()
        if not package(rel, args.os):
            raise ValueError(f"release {rel['tag_name']} has no package for {args.os}")
        latest = version_key(rel["tag_name"])
        if current is None or latest is None or latest <= current:
            emit("latest")
            return
        emit_offer(rel, args.os)
        return
    token, tests = read_key(), []
    if not token:
        emit("testkey", "missing")
    else:
        try:
            tests = test_releases(token, args.os)
            emit("testkey", "ok")
        except urllib.error.HTTPError as e:
            if e.code not in (401, 403, 404):
                raise
            emit("testkey", "refused")
    final = latest_release()
    if not package(final, args.os):
        final = None
    rel = pick(version, final, tests)
    if not rel:
        emit("latest")
        return
    emit_offer(rel, args.os)


def fetch(args: argparse.Namespace) -> None:
    token = read_key() if args.channel == "test" else ""
    if args.tag.startswith(TEST_PREFIX):
        if not token:
            raise ValueError("a test build needs the test builds key")
        with get(f"https://api.github.com/repos/{TEST_REPO}/releases/tags/{args.tag}", CHECK_TIMEOUT, token) as r:
            rel = json.load(r)
        tag, asset = rel["tag_name"], package(rel, args.os)
        if not asset:
            raise ValueError(f"test build {tag} has no package for {args.os}")
        url, accept = asset["url"], "application/octet-stream"  # the API's address: browser_download_url needs a login
    else:
        tag, asset = latest_asset(args.os)
        if tag != args.tag:
            raise ValueError(f"the latest release is now {tag}, not {args.tag}")
        url, accept, token = asset["browser_download_url"], "application/vnd.github+json", ""
    digest = asset.get("digest") or ""
    if not digest.startswith("sha256:"):
        raise ValueError(f"{asset['name']} has no sha256 on GitHub: not installed")
    dest = args.dest.resolve()
    dest.mkdir(parents=True, exist_ok=True)
    part = dest / (asset["name"] + ".part")
    h, done, total, step = hashlib.sha256(), 0, int(asset["size"]), max(1, int(asset["size"]) // 200)
    with get(url, FETCH_TIMEOUT, token, accept) as r, part.open("wb") as f:
        while chunk := r.read(1 << 20):
            f.write(chunk)
            h.update(chunk)
            if done // step != (done + len(chunk)) // step:
                emit("progress", done + len(chunk), total)
            done += len(chunk)
    if done != total or "sha256:" + h.hexdigest() != digest:
        part.unlink()
        raise ValueError(f"{asset['name']} came damaged ({done} of {total} bytes or another sha256): try again")
    if args.os == "linux":
        out = dest / asset["name"]
        part.replace(out)
        out.chmod(0o755)
        emit("ready", out)
        return
    new = dest / "new"
    shutil.rmtree(new, ignore_errors=True)
    with zipfile.ZipFile(part) as z:
        for name in z.namelist():  # nothing outside the folder, whatever the zip says
            if Path(name).is_absolute() or ".." in Path(name).parts:
                raise ValueError(f"{asset['name']} holds a path outside its folder: {name}")
        z.extractall(new)
    part.unlink()
    tops = [p for p in new.iterdir() if p.is_dir()]
    if len(tops) != 1 or not (tops[0] / "orbitals-together.exe").is_file():
        raise ValueError(f"{asset['name']} is not a package of the Orbitals port (no orbitals-together.exe)")
    emit("ready", tops[0])


def clean(args: argparse.Namespace) -> None:
    """The old program may still be closing when the new one starts this (Windows refuses to remove a running exe):
    each entry is tried again for CLEAN_WAIT seconds."""
    game, n = args.game.resolve(), 0
    for p in game.iterdir():
        if not p.name.endswith(OLD_SUFFIX):
            continue
        for _ in range(CLEAN_WAIT):
            try:
                shutil.rmtree(p) if p.is_dir() and not p.is_symlink() else p.unlink()
                n += 1
                break
            except PermissionError:
                time.sleep(1)
    shutil.rmtree(game / "update", ignore_errors=True)
    emit("cleaned", n)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    # the package's own Python runs natively, so its machine is the package's: an AArch64 AppImage updates to the same
    host = "windows" if os.name == "nt" else "linux-aarch64" if platform.machine() in ("aarch64", "arm64") else "linux"
    c = sub.add_parser("check")
    c.add_argument("--version", required=True, help="this program's (rt_port_version)")
    c.add_argument("--os", choices=ASSET_SUFFIX, default=host)
    c.add_argument("--channel", choices=("final", "test"), default="final")
    f = sub.add_parser("fetch")
    f.add_argument("--tag", required=True)
    f.add_argument("--dest", type=Path, required=True, help="where the download goes (next to what it replaces)")
    f.add_argument("--os", choices=ASSET_SUFFIX, default=host)
    f.add_argument("--channel", choices=("final", "test"), default="final")
    k = sub.add_parser("clean")
    k.add_argument("--game", type=Path, required=True)
    args = ap.parse_args()
    try:
        {"check": check, "fetch": fetch, "clean": clean}[args.cmd](args)
    except (OSError, ValueError, KeyError, zipfile.BadZipFile, urllib.error.URLError) as e:
        emit("error", args.cmd, str(e).replace("\n", " "))
        sys.exit(1)


if __name__ == "__main__":
    main()

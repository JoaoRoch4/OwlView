#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""yt-dlp from GitHub, built into the APK at every build.

The user, 2026-12-12: "se for para ter uma atualização automática do
yt-dlp, que seja o github como fonte e seja compilado durante a compilação
do app, não pelo maven". youtubedl-android (Maven, 0.18.1) still brings the
Python that runs it; its own yt-dlp (2025.11.12) is replaced by the file this
writes at android-build/ytdlp-res/raw/ytdlp, which wins over the library's raw
resource when Gradle merges them. The app never updates it from GitHub at
run time (ytdlp.cpp).

Each run: fetch the ref (a branch, a tag, a commit, or "latest", the newest
release tag) shallowly into <work>/src; when its commit changed, build the
zipapp with yt-dlp's own Makefile (the user, 2026-12-20: "Faz o maestro
compilar o gallerydl e ytpdl com o make"; until then this script copied
what the Makefile does): `make lazy-extractors yt-dlp-extra`, the yt-dlp
release, with the yt_dlp_ejs the Makefile pins (it downloads that wheel by
pip, its sha256 checked). It needs make, zip, unzip and pip. Then, for
speed over size (the user: "ajusta o makefile para O3"), the Makefile's zip
is written again: bytecode at -OO beside the sources (legacy name.pyc,
unchecked hashes) and stored, not deflated. Only the Python that runs this
script reads that bytecode; the 3.12 inside youtubedl-android skips it and
compiles the sources.

Offline, or when GitHub fails, the last build stays (or, with none, the
library's own yt-dlp). Never fails the app's build.
"""

from __future__ import annotations

import argparse
import compileall
import os
import py_compile
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

REPO = "https://github.com/yt-dlp/yt-dlp"
RELEASE_TAG = re.compile(r"^\d{4}\.\d{2}\.\d{2}(\.\d+)?$")
FIXED_TIME = (2000, 1, 1, 1, 1, 0)  # The Makefile's touch -t 200001010101.


def say(text: str) -> None:
    print(f"ytdlp_zipapp: {text}", flush=True)


def git(*args: str, cwd: Path | None = None) -> str:
    return subprocess.run(["git", *args], cwd=cwd, check=True, text=True,
                          capture_output=True, timeout=600).stdout.strip()


def latest_release(repo: str) -> str:
    tags: list[str] = []
    for line in git("ls-remote", "--tags", "--refs", repo).splitlines():
        tag = line.rsplit("/", 1)[-1]
        if RELEASE_TAG.match(tag):
            tags.append(tag)
    if not tags:
        raise RuntimeError("no release tag on GitHub")
    return max(tags, key=lambda t: [int(p) for p in t.split(".")])


def fetch(repo: str, ref: str, src: Path) -> str:
    """The ref checked out in src; its commit."""
    if not (src / ".git").is_dir():
        src.mkdir(parents=True, exist_ok=True)
        git("init", "-q", cwd=src)
    # The repository given now, whichever one the folder fetched before.
    if "origin" in git("remote", cwd=src).split():
        git("remote", "set-url", "origin", repo, cwd=src)
    else:
        git("remote", "add", "origin", repo, cwd=src)
    git("fetch", "-q", "--depth", "1", "origin", ref, cwd=src)
    git("checkout", "-q", "--detach", "--force", "FETCH_HEAD", cwd=src)
    git("clean", "-q", "-f", "-d", "-x", cwd=src)
    return git("rev-parse", "HEAD", cwd=src)


def make(src: Path) -> Path:
    """yt-dlp's own Makefile: the yt-dlp release's zipapp in src."""
    tool = shutil.which("make")
    if tool is None:
        raise RuntimeError("no make")
    subprocess.run([tool, "lazy-extractors", "yt-dlp-extra",
                    f"PYTHON={sys.executable}"],
                   cwd=src, check=True, capture_output=True, text=True,
                   timeout=900)
    return src / "yt-dlp"


def unpack(zipapp: Path, into: Path) -> None:
    """The Makefile's zipapp, unpacked (zipfile skips its #! line)."""
    shutil.rmtree(into, ignore_errors=True)
    with zipfile.ZipFile(zipapp) as zf:
        zf.extractall(into)


def write_zipapp(stage_dir: Path, out: Path, optimize: int | None) -> int:
    if optimize is not None:
        compileall.compile_dir(
            stage_dir, quiet=1, legacy=True, optimize=optimize,
            invalidation_mode=py_compile.PycInvalidationMode.UNCHECKED_HASH)
    files = sorted(p for p in stage_dir.rglob("*") if p.is_file())
    tmp = out.with_suffix(".tmp")
    out.parent.mkdir(parents=True, exist_ok=True)
    with open(tmp, "wb") as f:
        f.write(b"#!/usr/bin/env python3\n")
        with zipfile.ZipFile(f, "w", zipfile.ZIP_STORED) as zf:
            for path in files:
                info = zipfile.ZipInfo(path.relative_to(stage_dir).as_posix(), FIXED_TIME)
                info.external_attr = 0o644 << 16
                zf.writestr(info, path.read_bytes())
    os.chmod(tmp, 0o755)
    os.replace(tmp, out)
    return len(files)


def main() -> int:
    parser = argparse.ArgumentParser(description="yt-dlp from GitHub, built into the APK")
    parser.add_argument("--ref", default="master")
    parser.add_argument("--repo", default=REPO,
                        help="yt-dlp's repository (a local one: tests)")
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--optimize", default="2",
                        help="the bytecode's level (0-2), or none for no bytecode")
    args = parser.parse_args()
    work: Path = args.work
    out: Path = args.out
    built = work / "built-commit"
    try:
        ref = latest_release(args.repo) if args.ref == "latest" else args.ref
        commit = fetch(args.repo, ref, work / "src")
    except (subprocess.SubprocessError, OSError, RuntimeError) as error:
        detail = getattr(error, "stderr", "") or str(error)
        say(f"GitHub unreachable ({detail.strip()[:200]}): "
            + ("the last yt-dlp stays" if out.is_file()
               else "the APK keeps youtubedl-android's own"))
        return 0
    if out.is_file() and built.is_file() and built.read_text().strip() == commit:
        say(f"{ref} ({commit[:9]}) already built")
        return 0
    src = work / "src"
    try:
        unpack(make(src), work / "stage")
        optimize = None if args.optimize == "none" else int(args.optimize)
        count = write_zipapp(work / "stage", out, optimize)
    except (subprocess.SubprocessError, OSError, RuntimeError,
            zipfile.BadZipFile) as error:
        detail = (getattr(error, "stderr", "") or str(error)).strip()[-300:]
        say(f"building yt-dlp failed ({detail}): "
            + ("the last yt-dlp stays" if out.is_file()
               else "the APK keeps youtubedl-android's own"))
        return 0
    built.write_text(commit + "\n")
    version = re.search(r"__version__ = '([^']+)'",
                        (src / "yt_dlp" / "version.py").read_text())
    say(f"yt-dlp {version.group(1) if version else '?'} from {ref} "
        f"({commit[:9]}): {count} files, {out.stat().st_size // 1024} KiB -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

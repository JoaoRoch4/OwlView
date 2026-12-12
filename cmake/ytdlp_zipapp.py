#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""yt-dlp from GitHub, built into the APK at every build.

The user, 2026-12-12: "se for para ter uma atualização automática do
yt-dlp, que seja o github como fonte e seja compilado durante a compilação
do app, não pelo maven". youtubedl-android (Maven, 0.18.1) still brings the
Python that runs it; its own yt-dlp (2025.11.12) is replaced by the file this
writes at android-build/res/raw/ytdlp, which wins over the library's raw
resource when Gradle merges them. The app never updates it from GitHub at
run time (ytdlp.cpp).

Each run: fetch the ref (a branch, a tag, a commit, or "latest", the newest
release tag) shallowly into <work>/src; when its commit changed, build the
zipapp as yt-dlp's Makefile does for yt-dlp-extra (the yt-dlp release):

- the code: every *.py of each yt_dlp folder with an __init__.py (not the
  "__" ones), the *.js beside them (the YouTube solver's vendor files), and
  yt_dlp_ejs from the yt-dlp-ejs wheel the Makefile pins (PyPI, its sha256
  checked); yt_dlp/__main__.py at the top as __main__.py;
- lazy_extractors.py made first (yt-dlp starts without importing every
  extractor);
- speed over size (the user: "ajusta o makefile para O3"): bytecode at -OO
  beside the sources (legacy name.pyc, unchecked hashes) and the zip stored,
  not deflated. Only the Python that runs this script reads that bytecode;
  the 3.12 inside youtubedl-android skips it and compiles the sources.

Offline, or when GitHub fails, the last build stays (or, with none, the
library's own yt-dlp). Never fails the app's build.
"""

from __future__ import annotations

import argparse
import compileall
import hashlib
import json
import os
import py_compile
import re
import shutil
import subprocess
import sys
import urllib.request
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


def latest_release() -> str:
    tags: list[str] = []
    for line in git("ls-remote", "--tags", "--refs", REPO).splitlines():
        tag = line.rsplit("/", 1)[-1]
        if RELEASE_TAG.match(tag):
            tags.append(tag)
    if not tags:
        raise RuntimeError("no release tag on GitHub")
    return max(tags, key=lambda t: [int(p) for p in t.split(".")])


def fetch(ref: str, src: Path) -> str:
    """The ref checked out in src; its commit."""
    if not (src / ".git").is_dir():
        src.mkdir(parents=True, exist_ok=True)
        git("init", "-q", cwd=src)
        git("remote", "add", "origin", REPO, cwd=src)
    git("fetch", "-q", "--depth", "1", "origin", ref, cwd=src)
    git("checkout", "-q", "--detach", "--force", "FETCH_HEAD", cwd=src)
    git("clean", "-q", "-f", "-d", "-x", cwd=src)
    return git("rev-parse", "HEAD", cwd=src)


def makefile_value(makefile: str, name: str) -> str:
    match = re.search(rf"^{name}\s*=\s*(.+)$", makefile, re.M)
    if not match:
        raise RuntimeError(f"{name} not in yt-dlp's Makefile")
    return match.group(1).strip()


def ejs_wheel(src: Path, cache: Path) -> Path:
    """yt-dlp-ejs's wheel at the version and hash the Makefile pins."""
    makefile = (src / "Makefile").read_text()
    version = makefile_value(makefile, "EJS_VERSION")
    name = makefile_value(makefile, "EJS_WHEEL_NAME")
    digest = makefile_value(makefile, "EJS_WHEEL_HASH").removeprefix("sha256:")
    wheel = cache / name
    if wheel.is_file() and hashlib.sha256(wheel.read_bytes()).hexdigest() == digest:
        return wheel
    with urllib.request.urlopen(
            f"https://pypi.org/pypi/yt-dlp-ejs/{version}/json", timeout=60) as r:
        files: list[dict[str, str]] = json.load(r)["urls"]
    url = next(f["url"] for f in files if f["filename"] == name)
    with urllib.request.urlopen(url, timeout=120) as r:
        data = r.read()
    if hashlib.sha256(data).hexdigest() != digest:
        raise RuntimeError(f"{name}: sha256 differs from the Makefile's")
    cache.mkdir(parents=True, exist_ok=True)
    wheel.write_bytes(data)
    return wheel


def stage(src: Path, wheel: Path, into: Path) -> None:
    """The files of the zipapp, as the Makefile picks them."""
    shutil.rmtree(into, ignore_errors=True)
    package = src / "yt_dlp"
    for init in sorted(package.rglob("__init__.py")):
        folder = init.parent
        if "/__" in "/" + folder.relative_to(src).as_posix():
            continue
        for pattern in ("*.py", "*.js"):
            for file in folder.glob(pattern):
                target = into / file.relative_to(src)
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(file, target)
    # The *.js folders without an __init__.py (the solver's vendor files).
    for file in package.rglob("*.js"):
        target = into / file.relative_to(src)
        if not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(file, target)
    (into / "yt_dlp" / "__main__.py").unlink(missing_ok=True)
    shutil.copy2(package / "__main__.py", into / "__main__.py")
    with zipfile.ZipFile(wheel) as whl:
        for name in whl.namelist():
            if name.startswith("yt_dlp_ejs/") and name.endswith((".py", ".js")):
                whl.extract(name, into)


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
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--optimize", default="2",
                        help="the bytecode's level (0-2), or none for no bytecode")
    args = parser.parse_args()
    work: Path = args.work
    out: Path = args.out
    built = work / "built-commit"
    try:
        ref = latest_release() if args.ref == "latest" else args.ref
        commit = fetch(ref, work / "src")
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
        subprocess.run([sys.executable, "devscripts/make_lazy_extractors.py",
                        "yt_dlp/extractor/lazy_extractors.py"],
                       cwd=src, check=True, capture_output=True, timeout=600)
        wheel = ejs_wheel(src, work / "ejs")
        stage(src, wheel, work / "stage")
        optimize = None if args.optimize == "none" else int(args.optimize)
        count = write_zipapp(work / "stage", out, optimize)
    except (subprocess.SubprocessError, OSError, RuntimeError, StopIteration) as error:
        say(f"building yt-dlp failed ({error}): "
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

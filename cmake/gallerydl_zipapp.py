#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""gallery-dl from GitHub, built into the APK at every build, as yt-dlp is
(cmake/ytdlp_zipapp.py).

The user, 2026-12-14: "Baixe o repo do gallerydl e coloque um binario
compilado no apk igual ytpdl". GalleryDl.kt puts the zip this writes on
youtubedl-android's Python's PYTHONPATH and runs `-m gallery_dl`.

Each run: fetch the ref (a branch, a tag, a commit, or "latest", the newest
v* release tag) shallowly into <work>/src; when its commit or the pinned
dependencies changed, build the zip:

- the code: every *.py of the gallery_dl package (not the tests, not
  setup.py);
- its dependencies (requests and what requests needs), pinned in the
  requirements file, each from its own GitHub repository at the pin's tag
  (the user, 2026-12-20: "O gallerydl do gh"; until then pure-Python wheels
  from PyPI by pip): the package's files as the wheel has them (checked
  file by file on 2026-12-20: the same bytes), with the _version.py that
  urllib3's build writes;
- the zip made by make, with android/gallerydl/Makefile (the user,
  2026-12-20: "Faz o maestro compilar o gallerydl e ytpdl com o make");
- then, speed over size, as yt-dlp's: that zip written again with bytecode
  at -OO beside the sources (legacy name.pyc, unchecked hashes; only a
  Python of the same version reads it), stored, not deflated.

Offline, or when GitHub fails, the last build stays; with none, the
gallery-dl pinned in the requirements and its dependencies come from PyPI
(pip, the only use of it). Never fails the app's build.

    gallerydl_zipapp.py --requirements <file> --work <dir> --out <zip>
        [--ref master] [--repo <url or path>] [--optimize 2|1|0|none]
        [--find-links <dir>]  (a folder of wheels in place of PyPI: tests)
        [--dep-repos <dir>]   (<dir>/<name>, a repository in place of each
                               dependency's on GitHub: tests)
"""

from __future__ import annotations

import argparse
import compileall
import hashlib
import os
import py_compile
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path
from typing import NamedTuple

REPO = "https://github.com/mikf/gallery-dl"
MAKEFILE = Path(__file__).resolve().parents[1] / "android" / "gallerydl" / "Makefile"
RELEASE_TAG = re.compile(r"^v\d+\.\d+\.\d+$")
FIXED_TIME = (2000, 1, 1, 1, 1, 0)
PACKAGE = "gallery_dl"


class Source(NamedTuple):
    """Where a pinned dependency's code is: its repository, the tag of a
    version, the package's folder in it."""

    repo: str
    tag: str
    folder: str


# The dependencies in the requirements file, by their normalized names.
SOURCES = {
    "requests": Source("https://github.com/psf/requests", "v{}", "src/requests"),
    "urllib3": Source("https://github.com/urllib3/urllib3", "{}", "src/urllib3"),
    "idna": Source("https://github.com/kjd/idna", "v{}", "idna"),
    "charset_normalizer": Source("https://github.com/jawah/charset_normalizer",
                                 "{}", "src/charset_normalizer"),
    "certifi": Source("https://github.com/certifi/python-certifi", "{}",
                      "certifi"),
}
# Not in the wheels: the optional Cython sources and the packages' tests.
LEFT_OUT = {".pyx", ".pxd", ".c"}


def say(text: str) -> None:
    print(f"gallerydl_zipapp: {text}", flush=True)


def git(*args: str, cwd: Path | None = None) -> str:
    return subprocess.run(["git", *args], cwd=cwd, check=True, text=True,
                          capture_output=True, timeout=600).stdout.strip()


def latest_release(repo: str) -> str:
    tags = [line.rsplit("/", 1)[-1]
            for line in git("ls-remote", "--tags", "--refs", repo).splitlines()]
    tags = [t for t in tags if RELEASE_TAG.match(t)]
    if not tags:
        raise RuntimeError("no release tag")
    return max(tags, key=lambda t: [int(p) for p in t[1:].split(".")])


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


def pins(requirements: Path) -> list[str]:
    return [line.strip() for line in requirements.read_text().splitlines()
            if line.strip() and not line.lstrip().startswith("#")]


def wheel_name(pin: str) -> str:
    return pin.split("==")[0].strip().lower().replace("-", "_")


def stage_dependency(pin: str, work: Path, into: Path,
                     dep_repos: Path | None) -> None:
    """A pinned dependency's package, from its repository at the pin's tag."""
    name = wheel_name(pin)
    if name not in SOURCES or "==" not in pin:
        raise RuntimeError(f"{pin}: no repository known (SOURCES)")
    version = pin.split("==")[1].strip()
    source = SOURCES[name]
    repo = str(dep_repos / name) if dep_repos else source.repo
    src = work / "deps" / name
    fetch(repo, "refs/tags/" + source.tag.format(version), src)
    package = src / source.folder
    if not (package / "__init__.py").is_file():
        raise RuntimeError(f"{pin}: no {source.folder}/__init__.py")
    for file in sorted(package.rglob("*")):
        rel = file.relative_to(package)
        if (not file.is_file() or file.suffix in LEFT_OUT
                or "tests" in rel.parts or "__pycache__" in rel.parts):
            continue
        target = into / name / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(file, target)
    if name == "urllib3":
        # Written by urllib3's build (hatch-vcs), not in the repository.
        numbers = ", ".join(str(int(part)) if part.isdigit() else repr(part)
                            for part in version.split("."))
        (into / name / "_version.py").write_text(
            f"__version__ = version = {version!r}\n"
            f"__version_tuple__ = version_tuple = ({numbers},)\n"
            "__commit_id__ = commit_id = None\n")


def download(wanted: list[str], cache: Path, find_links: Path | None) -> None:
    """The pinned wheels into cache (pure Python, for 3.12)."""
    if not wanted:
        return
    cache.mkdir(parents=True, exist_ok=True)
    where = (["--no-index", "--find-links", str(find_links)]
             if find_links else [])
    subprocess.run(
        [sys.executable, "-m", "pip", "download", "--quiet", "--no-deps",
         "--disable-pip-version-check", "--only-binary=:all:",
         "--platform", "any", "--python-version", "3.12",
         "--implementation", "py", "--abi", "none", *where,
         "-d", str(cache), *wanted],
        check=True, capture_output=True, text=True, timeout=600)


def unpack_wheels(wanted: list[str], cache: Path, into: Path) -> None:
    """The wanted wheels' files into into, without their metadata folders."""
    names = {wheel_name(pin) for pin in wanted}
    versions = {wheel_name(pin): pin.split("==")[1].strip()
                for pin in wanted if "==" in pin}
    for wheel in sorted(cache.glob("*.whl")):
        name, version = wheel.name.split("-")[:2]
        name = name.lower()
        if name not in names or versions.get(name, version) != version:
            continue
        with zipfile.ZipFile(wheel) as source:
            for item in source.infolist():
                # The metadata and console scripts are no use on PYTHONPATH.
                if ".dist-info/" in item.filename or ".data/" in item.filename:
                    continue
                target = into / item.filename
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(source.read(item))


def make_zip(src: Path | None, deps: Path, out: Path) -> None:
    """The zip, by make with android/gallerydl/Makefile."""
    tool = shutil.which("make")
    if tool is None:
        raise RuntimeError("no make")
    if src is not None and not (src / PACKAGE / "__init__.py").is_file():
        raise RuntimeError(f"no {PACKAGE} package in the repository")
    out.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([tool, "-f", str(MAKEFILE),
                    f"SRC={src.resolve() if src else ''}",
                    f"DEPS={deps.resolve()}", f"OUT={out.resolve()}"],
                   check=True, capture_output=True, text=True, timeout=600)


def unpack(zip_path: Path, into: Path) -> None:
    shutil.rmtree(into, ignore_errors=True)
    with zipfile.ZipFile(zip_path) as zf:
        zf.extractall(into)


def write_zip(stage: Path, out: Path, optimize: int | None) -> int:
    if optimize is not None:
        compileall.compile_dir(
            stage, quiet=1, legacy=True, optimize=optimize,
            invalidation_mode=py_compile.PycInvalidationMode.UNCHECKED_HASH)
    files = sorted(p for p in stage.rglob("*") if p.is_file())
    out.parent.mkdir(parents=True, exist_ok=True)
    tmp = out.with_suffix(".tmp")
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_STORED) as zf:
        for path in files:
            info = zipfile.ZipInfo(path.relative_to(stage).as_posix(), FIXED_TIME)
            info.external_attr = 0o644 << 16
            zf.writestr(info, path.read_bytes())
    os.replace(tmp, out)
    return len(files)


def version_of(stage: Path) -> str:
    match = re.search(r"""__version__\s*=\s*["']([^"']+)["']""",
                      (stage / PACKAGE / "version.py").read_text()
                      if (stage / PACKAGE / "version.py").is_file() else "")
    return match.group(1) if match else "?"


def build(args: argparse.Namespace, deps: list[str], src: Path | None,
          from_pypi: list[str]) -> int:
    """The zip from src's package (or the pinned wheel) and the dependencies."""
    packages = args.work / "packages"
    shutil.rmtree(packages, ignore_errors=True)
    packages.mkdir(parents=True)
    if src is not None:
        # GitHub answered: the dependencies from their repositories too.
        for pin in deps:
            stage_dependency(pin, args.work, packages, args.dep_repos)
    else:
        cache = args.work / "wheels"
        download(deps + from_pypi, cache, args.find_links)
        unpack_wheels(deps + from_pypi, cache, packages)
    made = args.work / "make" / "gallerydl.zip"
    make_zip(src, packages, made)
    stage = args.work / "stage"
    unpack(made, stage)
    optimize = None if args.optimize == "none" else int(args.optimize)
    count = write_zip(stage, args.out, optimize)
    say(f"gallery-dl {version_of(stage)}: {count} files, "
        f"{args.out.stat().st_size // 1024} KiB -> {args.out}")
    return count


def main() -> int:
    parser = argparse.ArgumentParser(description="gallery-dl from GitHub, built into the APK")
    parser.add_argument("--ref", default="master")
    parser.add_argument("--repo", default=REPO)
    parser.add_argument("--requirements", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--optimize", default="2")
    parser.add_argument("--find-links", type=Path)
    parser.add_argument("--dep-repos", type=Path)
    args = parser.parse_args()
    all_pins = pins(args.requirements)
    own = [p for p in all_pins if wheel_name(p) == PACKAGE]
    deps = [p for p in all_pins if wheel_name(p) != PACKAGE]
    built = args.work / "built"
    try:
        ref = latest_release(args.repo) if args.ref == "latest" else args.ref
        commit = fetch(args.repo, ref, args.work / "src")
    except (subprocess.SubprocessError, OSError, RuntimeError) as error:
        detail = (getattr(error, "stderr", "") or str(error)).strip()[:200]
        if args.out.is_file():
            say(f"GitHub unreachable ({detail}): the last gallery-dl stays")
            return 0
        say(f"GitHub unreachable ({detail}): the pinned one from PyPI")
        try:
            build(args, deps, None, own)
        except (subprocess.SubprocessError, OSError, RuntimeError) as late:
            say(f"PyPI unreachable too ({late}): no gallery-dl in the APK")
        return 0
    # The dependencies' sources count: a zip from PyPI's wheels is built
    # again from GitHub's tags.
    key = commit + " " + hashlib.sha256(
        "\n".join(deps + [repr(SOURCES)]).encode()).hexdigest()
    if args.out.is_file() and built.is_file() and built.read_text().strip() == key:
        say(f"{ref} ({commit[:9]}) already built")
        return 0
    try:
        build(args, deps, args.work / "src", [])
    except (subprocess.SubprocessError, OSError, RuntimeError,
            zipfile.BadZipFile) as error:
        detail = (getattr(error, "stderr", "") or str(error)).strip()[-300:]
        say(f"building gallery-dl failed ({detail}): "
            + ("the last one stays" if args.out.is_file() else "none in the APK"))
        return 0
    built.write_text(key + "\n")
    say(f"from {ref} ({commit[:9]})")
    return 0


if __name__ == "__main__":
    sys.exit(main())

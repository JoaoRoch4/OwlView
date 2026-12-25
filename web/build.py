#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""The interface's page (web/README.md) into build/web/site.

    web/build.py            builds it; on the phone, fetches what the cloud built
    web/build.py --serve    and then serves it: http://127.0.0.1:8790
    web/build.py --list     what it has and what it lacks; changes nothing
    web/build.py --ready    the cloud's engine on a computer too: no compiling

It finds Qt for WebAssembly, the same Qt for this computer and Emscripten by
themselves, and downloads the ones that are missing (up to 4 GB once unpacked)
into ~/.cache/owlview-web. The user, 2026-12-25, after build.sh had only said
"QT_WASM: Qt for WebAssembly": "faz um .py em vez de sh".

Never compiled on the phone: its engine comes from the workflow Web, by gh.

    OWLVIEW_WEB_TOOLS   where to download to
    QT_WASM, QT_HOST    a Qt of your own (…/wasm_singlethread, …/gcc_64)
    OWL_STL             owl-stl's source at the app's commit
    BUILD_TYPE          CMake's (default: MinSizeRel)
"""

from __future__ import annotations

import argparse
import io
import json
import os
import platform
import re
import shlex
import shutil
import subprocess
import sys
import tarfile
import urllib.request
import zipfile
from collections.abc import Mapping, Sequence
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUT = ROOT / "build" / "web"
SITE = OUT / "site"
TOOLS = Path(
    os.environ.get("OWLVIEW_WEB_TOOLS")
    or Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache") / "owlview-web"
)
REPOSITORY = "JoaoRoch4/OwlView"

QT = "6.12.1"
# The one that Qt was built with (its QtPublicWasmToolchainHelpers.cmake).
EMSCRIPTEN = "5.0.5"
# The first Node that runs a .mts as it is.
NODE = (22, 18)

PHONE = Path("/data/data/com.termux").exists()
# Qt's own tools for a computer, as .github/qt-download.py gets them.
COMPILES = platform.system() == "Linux" and platform.machine() == "x86_64" and not PHONE

# How each package manager calls a program's package.
PACKAGES: Mapping[str, Mapping[str, str]] = {
    "dnf": {"ninja": "ninja-build", "node": "nodejs", "npm": "nodejs-npm", "7z": "7zip"},
    "apt-get": {"ninja": "ninja-build", "node": "nodejs", "7z": "7zip"},
}


class Stop(Exception):
    """What the person has to know; printed alone, with no traceback."""


def run(argv: Sequence[str | Path], cwd: Path = ROOT, env: Mapping[str, str] | None = None) -> None:
    words = [str(word) for word in argv]
    where = "" if cwd == ROOT else f"   (in {os.path.relpath(cwd, ROOT)})"
    print(f"$ {shlex.join(words)}{where}", flush=True)
    code = subprocess.run(words, cwd=cwd, env=env, check=False).returncode
    if code != 0:
        raise Stop(f"{words[0]} failed ({code}): its own words are above")


def said(*argv: str) -> str:
    """What a program prints; nothing if it isn't there or fails."""
    try:
        return subprocess.run(argv, cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return ""


# --- what it needs ----------------------------------------------------------


def lacking(programs: Sequence[str]) -> list[str]:
    def there(name: str) -> bool:
        names = ("7z", "7zz", "7za") if name == "7z" else (name,)
        return any(shutil.which(one) for one in names)

    return [name for name in programs if not there(name)]


def need(programs: Sequence[str]) -> None:
    missing = lacking(programs)
    if missing:
        manager = next((one for one in PACKAGES if shutil.which(one)), None)
        how = ""
        if manager is not None:
            packages = " ".join(PACKAGES[manager].get(name, name) for name in missing)
            how = f"\n  sudo {manager} install {packages}"
        raise Stop(f"missing: {', '.join(missing)}{how}")
    if "node" in programs:
        version = re.match(r"v(\d+)\.(\d+)", said("node", "--version"))
        if version and (int(version[1]), int(version[2])) < NODE:
            raise Stop(f"Node {version[0]} is too old: {NODE[0]}.{NODE[1]} or newer")


def qt(kind: str, variable: str) -> Path | None:
    """The Qt of that kind (its folder's name): the person's, or one found."""
    if own := os.environ.get(variable):
        if not (Path(own) / "bin").is_dir():
            raise Stop(f"{variable}={own}: there is no Qt there")
        return Path(own)
    for folder in (TOOLS / "Qt", Path.home() / "Qt", Path("/opt/Qt")):
        # qt-cmake is what an install broken half-way lacks: it comes last.
        if (folder / QT / kind / "bin" / "qt-cmake").exists():
            return folder / QT / kind
    return None


def version_of(emscripten: Path) -> str:
    try:
        return (emscripten / "emscripten-version.txt").read_text("utf-8").strip().strip('"')
    except OSError:
        return ""


def emsdk() -> Path | None:
    """An emsdk whose active Emscripten is the one Qt asks for."""
    own = os.environ.get("EMSDK")
    for folder in (*([Path(own)] if own else []), TOOLS / "emsdk", Path.home() / "emsdk", Path("/opt/emsdk")):
        if version_of(folder / "upstream" / "emscripten") == EMSCRIPTEN:
            return folder
    return None


def get_tools() -> tuple[Path, Path, Path]:
    """Qt for WebAssembly, the computer's and emsdk, downloaded if missing."""
    host = qt("gcc_64", "QT_HOST")
    wasm = qt("wasm_singlethread", "QT_WASM")
    sdk = emsdk()
    if host is None or wasm is None:
        need(["7z"])
    if host is None:
        print(f"== Qt {QT} for this computer, into {TOOLS / 'Qt'}", flush=True)
        run([sys.executable, ROOT / ".github" / "qt-download.py", QT, TOOLS / "Qt", "desktop"])
        host = TOOLS / "Qt" / QT / "gcc_64"
    if wasm is None:
        print(f"== Qt {QT} for WebAssembly, into {TOOLS / 'Qt'}", flush=True)
        run([sys.executable, HERE / "tools" / "get_qt.py", QT, TOOLS / "Qt"])
        wasm = TOOLS / "Qt" / QT / "wasm_singlethread"
    if sdk is None:
        # A copy of the page's own: another project may want ~/emsdk as it is.
        sdk = TOOLS / "emsdk"
        print(f"== Emscripten {EMSCRIPTEN}, into {sdk}", flush=True)
        if not (sdk / "emsdk").exists():
            need(["git"])
            run(["git", "clone", "-q", "--depth", "1", "https://github.com/emscripten-core/emsdk", sdk])
        run([sdk / "emsdk", "install", EMSCRIPTEN])
        run([sdk / "emsdk", "activate", EMSCRIPTEN])
    return wasm, host, sdk


def owl_stl() -> Path:
    """owl-stl's source at the app's commit (cmake/owl.cmake)."""
    if own := os.environ.get("OWL_STL"):
        return Path(own)
    found = re.search(r"^set\(OWL_STL_COMMIT ([0-9a-f]+)\)$", (ROOT / "cmake/owl.cmake").read_text("utf-8"), re.M)
    if found is None:
        raise Stop("cmake/owl.cmake names no OWL_STL_COMMIT any more")
    folder = OUT / f"owl-stl-{found[1]}"
    if not folder.exists():
        print(f"== owl-stl {found[1][:8]}", flush=True)
        url = f"https://github.com/JoaoRoch4/owl-stl/archive/{found[1]}.tar.gz"
        with urllib.request.urlopen(url, timeout=120) as reply:
            packed = io.BytesIO(reply.read())
        # Whole or not there at all.
        half = OUT / "owl-stl.part"
        shutil.rmtree(half, ignore_errors=True)
        with tarfile.open(fileobj=packed) as archive:
            archive.extractall(half, filter="data")
        next(half.iterdir()).rename(folder)
        half.rmdir()
    return folder


# --- the two ways to a page ---------------------------------------------------


def build() -> None:
    need(["cmake", "ninja", "node", "npm"])
    wasm, host, sdk = get_tools()
    env = dict(os.environ)
    env["EMSDK"] = str(sdk)
    env["PATH"] = os.pathsep.join([str(sdk), str(sdk / "upstream" / "emscripten"), env.get("PATH", "")])
    options = [
        f"-DCMAKE_BUILD_TYPE={os.environ.get('BUILD_TYPE', 'MinSizeRel')}",
        f"-DQT_HOST_PATH={host}",
        f"-DOWL_STL_DIR={owl_stl()}",
    ]
    if shutil.which("ccache"):
        options.append("-DCMAKE_CXX_COMPILER_LAUNCHER=ccache")
        # Without them it takes nothing that uses the precompiled header.
        env.setdefault("CCACHE_SLOPPINESS", "pch_defines,time_macros,include_file_mtime,include_file_ctime")
    print("== the engine", flush=True)
    run([wasm / "bin" / "qt-cmake", "-S", HERE, "-B", OUT / "wasm", "-G", "Ninja", *options], env=env)
    run(["cmake", "--build", OUT / "wasm", "--target", "owlview"], env=env)
    print("== the page", flush=True)
    typescript = HERE / "ts"
    if not (typescript / "node_modules").is_dir():
        run(["npm", "ci"], cwd=typescript)
    run(["npm", "run", "build"], cwd=typescript)
    run(["npm", "run", "site"], cwd=typescript)


def newest_green(branch: str) -> dict[str, str] | None:
    path = f"repos/{REPOSITORY}/actions/workflows/web.yml/runs?branch={branch}&status=success&per_page=1"
    fields = "{id: (.id|tostring), commit: .head_sha[0:8], branch: .head_branch, when: .created_at}"
    text = said("gh", "api", path, "--jq", f".workflow_runs[0] // empty | {fields}")
    return json.loads(text) if text else None


def fetch() -> None:
    """The page as the cloud built it, by the workflow Web."""
    need(["gh"])
    here = said("git", "branch", "--show-current")
    found = next((one for branch in (here, "main") if branch and (one := newest_green(branch))), None)
    mark = SITE / "run.txt"
    if found is None:
        if mark.exists():
            print("note: gh doesn't answer: the page of the last time stays")
            return
        raise Stop(f"gh shows no green run of Web on {here or 'this commit'} nor on main: gh auth status")
    if mark.exists() and mark.read_text("utf-8") == found["id"]:
        print(f"== the engine of {found['commit']} is here already")
        return
    print(f"== the engine of {found['commit']} ({found['branch']}, {found['when'][:10]}), from the cloud", flush=True)
    listed = f"repos/{REPOSITORY}/actions/runs/{found['id']}/artifacts"
    artifact = said("gh", "api", listed, "--jq", '.artifacts[]|select(.name=="owlview-web" and (.expired|not)).id')
    if not artifact:
        raise Stop("GitHub no longer keeps that run's page: gh workflow run web.yml -R " + REPOSITORY)
    packed = subprocess.run(
        ["gh", "api", f"repos/{REPOSITORY}/actions/artifacts/{artifact}/zip"], capture_output=True, check=False
    )
    if packed.returncode != 0:
        raise Stop(f"the page didn't come: {packed.stderr.decode(errors='replace').strip()}")
    shutil.rmtree(SITE, ignore_errors=True)
    with zipfile.ZipFile(io.BytesIO(packed.stdout)) as archive:
        archive.extractall(SITE)
    mark.write_text(found["id"], "utf-8")
    # serve.mts prefers an engine built here to the site's.
    built = OUT / "wasm" / "owlview.wasm"
    if built.exists():
        print(f"note: --serve shows the engine built here, {os.path.relpath(built, ROOT)}, not this one")


def report(ready: bool) -> None:
    def line(what: str, where: object) -> None:
        print(f"{'ok  ' if where else 'todo'}  {what}: {where or 'to download'}")

    if ready:
        print("the engine comes from the cloud: nothing is compiled here")
        programs = ["gh", "node"]
    else:
        print(f"downloads go to {TOOLS}")
        line(f"Qt {QT} for WebAssembly", qt("wasm_singlethread", "QT_WASM"))
        line(f"Qt {QT} for this computer", qt("gcc_64", "QT_HOST"))
        line(f"Emscripten {EMSCRIPTEN}", emsdk())
        programs = ["cmake", "ninja", "node", "npm", "git", "7z", "ccache"]
    missing = lacking(programs)
    for name in programs:
        print(f"{'miss' if name in missing else 'ok  '}  {name}{' (optional)' if name == 'ccache' else ''}")


def main() -> None:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter, allow_abbrev=False
    )
    parser.add_argument("--ready", action="store_true", help="the engine the cloud built, not one compiled here")
    parser.add_argument("--serve", action="store_true", help="serve the page once it is there")
    parser.add_argument("--port", type=int, default=8790)
    parser.add_argument("--list", action="store_true", help="what it has and what it lacks; changes nothing")
    parser.add_argument("--tools", action="store_true", help="only find or download Qt and Emscripten")
    args = parser.parse_args()
    ready: bool = args.ready or not COMPILES
    if args.list:
        return report(ready)
    if args.tools:
        for tool in get_tools():
            print(tool)
        return
    OUT.mkdir(parents=True, exist_ok=True)
    fetch() if ready else build()
    print(f"== done: {os.path.relpath(SITE, ROOT)}", flush=True)
    if not args.serve:
        print(f"to see it: {os.path.relpath(HERE / 'build.py')} --serve")
        return
    need(["node"])
    run(["node", HERE / "ts" / "serve.mts", str(args.port)])


if __name__ == "__main__":
    try:
        main()
    except Stop as why:
        sys.exit(f"build.py: {why}")
    except KeyboardInterrupt:
        sys.exit(130)

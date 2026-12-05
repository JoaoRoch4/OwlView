#!/usr/bin/env python3
"""Compiles buildApk (buildApk.py and the buildapk package) into one
executable with Nuitka, for where it runs: ./buildApk-termux (ARM64, native
Termux) on the phone, ./buildApk-linux (x86_64, glibc) on the Linux PC
(2026-11-10, the user's request: --elf for each). The Windows one is
build_exe.py's.

    python3 buildapk/build_elf.py            # from the root, or ./buildApk.py --elf
    python3 buildapk/build_elf.py --clean    # the environment anew too

On the PC it is plain: buildapk/.venv-linux (this Python, Nuitka and
patchelf), Nuitka with one job per thread, then the same test. What follows
is the phone's.

It runs natively (from the container it runs itself again through `native`):
the executable links Termux's bionic libc and Python, which the container
lacks; so it runs only there, and the container keeps buildApk.py. Steps:
  env      buildapk/.venv, Termux's Python with requirements-elf.txt (Nuitka,
           pinned), made or brought up to date when that file changes;
  build    Nuitka --onefile, compile jobs by free memory (700 MB each, 2 to
           4; Android's low-memory killer takes Termux down otherwise; no
           apps closed); its build in buildapk/build/ (gitignored);
  test     the executable's --usage, then a light run of its own:
           -xkb -N -a -o naturalorder (one AST, no boost).
buildApk.py's worker runs the executable only while it is newer than every
source (common.worker_command), so an older one never runs stale logic.

Two things in Nuitka don't expect Android, worked around without touching
it (from ~/apkmod's tools/build_arm.py): Android's ldd output (see LDD) and
SCons probing tools Nuitka's trimmed copy lacks (ABSENT_TOOLS).
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import time
from collections.abc import Generator
from contextlib import contextmanager
from pathlib import Path

ROOT = Path(os.path.realpath(__file__)).parent.parent
PACKAGE = ROOT / "buildapk"
VENV = PACKAGE / ".venv"
REQUIREMENTS = PACKAGE / "requirements-elf.txt"
STAMP = VENV / ".requirements-installed"
BUILD = PACKAGE / "build" / "nuitka"
OUTPUT = ROOT / "buildApk-termux"
# Where a new build waits for its test: the worker runs OUTPUT whenever it is
# newer than the sources, so only a tested build may take its place.
STAGED = ROOT / "buildApk-termux.new"
PREFIX = "/data/data/com.termux/files/usr"
# The Python the environment is made of, in Termux: the 3.15 built there
# (2026-12-01; the user, 2026-12-03: "usa o python do uv que só python"), not
# the system's 3.14 ($PREFIX/bin/python3). The executable links it.
TERMUX_PYTHON = "/data/data/com.termux/files/home/python-3.15/bin/python3.15"
# On the Linux PC (no Termux under it, no `native`): its own names.
LINUX = not Path(PREFIX).is_dir() and shutil.which("native") is None
# In native Termux rather than the container: Android has no
# /etc/os-release, Fedora has. Not by sys.prefix: uv's Python in the
# container gives its real path, the rootfs under PREFIX (2026-12-03), and
# TERMUX_PYTHON lives outside it.
NATIVE = not LINUX and not Path("/etc/os-release").exists()
if LINUX:
    VENV = PACKAGE / ".venv-linux"
    STAMP = VENV / ".requirements-installed"
    BUILD = PACKAGE / "build" / "nuitka-linux"
    OUTPUT = ROOT / "buildApk-linux"
    STAGED = ROOT / "buildApk-linux.new"
# Nuitka's standalone mode on Linux rewrites rpaths with patchelf, which
# Fedora lacks unless installed: its wheel, in the PC's environment only.
LINUX_EXTRA = ("patchelf==0.19.3.0",)
JOB_MEMORY_MB = 700
MIN_JOBS, MAX_JOBS = 2, 4

# Nuitka reads ldd to find the libraries to bundle. Android's ldd differs from
# glibc's in three ways, fixed by this wrapper on Nuitka's PATH:
# - it lists the vDSO as "linux-vdso.so.1 => [vdso]", which Nuitka takes for
#   a relative path ("Found a dependency with a relative path");
# - it prints the resolved file (libbz2.so.1.0 => .../libbz2.so.1.0.8), which
#   Nuitka bundles under that name, so the loader never finds libbz2.so.1.0:
#   the path is put back to the requested name when that link exists;
# - it lists Android's own libraries (/system, /apex), which must come from
#   the system at run time, not from the bundle.
LDD = f'''\
#!{PREFIX}/bin/python3
import os, re, subprocess, sys

res = subprocess.run(["/system/bin/ldd", *sys.argv[1:]],
                     capture_output=True, text=True)
for line in res.stdout.splitlines():
    m = re.match(r"(\\s*)(\\S*) => (\\S+)(.*)", line)
    if not m:
        print(line)
        continue
    indent, name, path, rest = m.groups()
    if path == "[vdso]" or path.startswith(("/system/", "/apex/", "/vendor/")):
        continue
    wanted = os.path.join(os.path.dirname(path), name)
    if name and os.path.exists(wanted):
        path = wanted
    print(f"{{indent}}{{name}} => {{path}}{{rest}}")
sys.stderr.write(res.stderr)
sys.exit(res.returncode)
'''

ABSENT_TOOLS = '''\
# Written by buildapk/build_elf.py into buildapk/.venv, imported at start by
# the .pth beside it: only that environment's Python (Nuitka, and the SCons
# Nuitka runs with it) loads it.
import importlib.abc
import importlib.machinery
import sys


class _AbsentTool(importlib.abc.MetaPathFinder, importlib.abc.Loader):
    """A SCons tool module that doesn't exist, for tools SCons only probes."""

    def find_spec(self, name, path=None, target=None):
        if name.startswith("SCons.Tool.") and name.count(".") == 2:
            return importlib.machinery.ModuleSpec(name, self)
        return None

    def create_module(self, spec):
        return None

    def exec_module(self, module):
        module.generate = lambda env: None
        module.exists = lambda env: False


sys.meta_path.append(_AbsentTool())  # last: real modules still win
'''


class Failure(Exception):
    """A step failed; the message says which and why."""


@contextmanager
def step(name: str) -> Generator[None, None, None]:
    """Prints the step's name, then how long it took."""
    print(f"\n==> {name}", flush=True)
    start = time.monotonic()
    yield
    print(f"==> {name}: {time.monotonic() - start:.1f} s", flush=True)


def available_mb() -> int:
    """MemAvailable from /proc/meminfo, in MB (0 if unreadable)."""
    try:
        for line in Path("/proc/meminfo").read_text().splitlines():
            if line.startswith("MemAvailable:"):
                return int(line.split()[1]) // 1024
    except OSError:
        pass
    return 0


def run(command: list[str], cwd: Path | None = None,
        env: dict[str, str] | None = None) -> None:
    """Runs command, its output as it comes; a Failure when it fails."""
    print("+", " ".join(command), flush=True)
    if subprocess.run(command, cwd=cwd, env=env, check=False).returncode:
        raise Failure(f"{Path(command[0]).name} failed (see above)")


def venv_python() -> str:
    return str(VENV / "bin" / "python3")


def base_python() -> str:
    """The Python the environment is made of: this one on the PC,
    TERMUX_PYTHON in Termux."""
    return sys.executable if LINUX else TERMUX_PYTHON


def of_another_python() -> bool:
    """Whether the environment was made of another Python than
    base_python() (pyvenv.cfg's home): the 3.14's, before 2026-12-03."""
    config = VENV / "pyvenv.cfg"
    if not config.exists():
        return True
    homes = [line.partition("=")[2].strip()
             for line in config.read_text().splitlines()
             if line.partition("=")[0].strip() == "home"]
    return homes != [str(Path(base_python()).parent)]


def environment(clean: bool) -> None:
    """buildapk/.venv with requirements-elf.txt, anew when that changed or
    the Python did. Its own pip, not uv's: uv takes Termux's 3.15 for
    Android, while the wheels it builds say linux_aarch64, and refuses them
    (nuitka, 2026-12-03)."""
    if VENV.exists() and (clean or of_another_python()):
        shutil.rmtree(VENV)
    if not VENV.exists():
        run([base_python(), "-m", "venv", "--prompt", "owl-elf", str(VENV)])
    if STAMP.exists() and STAMP.stat().st_mtime >= REQUIREMENTS.stat().st_mtime:
        print("(the environment is up to date with requirements-elf.txt)")
        return
    run([venv_python(), "-m", "pip", "install", "--upgrade", "pip"])
    run([venv_python(), "-m", "pip", "install", "-r", str(REQUIREMENTS),
         *(LINUX_EXTRA if LINUX else ())])
    STAMP.touch()


def nuitka_environment() -> dict[str, str]:
    """Nuitka's PATH (the ldd wrapper first), and the absent SCons tools
    answered in the environment's Python.

    SCons's DefaultEnvironment looks for gcc on its own fixed PATH (none on
    Android), then probes fallbacks such as 'ilink' that Nuitka's trimmed
    SCons leaves out ("No tool module 'ilink' found"). Nuitka clears
    PYTHONPATH and SCons's site dir for its SCons run, which it starts with
    the venv's Python: a module there, imported by a .pth in its
    site-packages, answers absent tools with an empty one. Until 2026-10-25
    it was a usercustomize under PYTHONUSERBASE, which a venv without the
    system's site-packages never loads (site.ENABLE_USER_SITE is False
    there), so the build always failed on 'ilink'."""
    bin_dir = BUILD / "bin"
    bin_dir.mkdir(parents=True, exist_ok=True)
    ldd = bin_dir / "ldd"
    ldd.write_text(LDD)
    ldd.chmod(0o755)
    # The environment's, not this Python's version (2026-12-03: started by
    # another Python, it wrote into a site-packages that wasn't there).
    site_packages = next((VENV / "lib").glob("python3.*/site-packages"))
    (site_packages / "_buildapk_absent_tools.py").write_text(ABSENT_TOOLS)
    (site_packages / "_buildapk_absent_tools.pth").write_text(
        "import _buildapk_absent_tools\n")
    shutil.rmtree(BUILD / "pyuser", ignore_errors=True)  # The old way's.
    return dict(os.environ, PATH=f"{bin_dir}:{PREFIX}/bin:/system/bin",
                PYTHONPATH=str(ROOT))


def build() -> None:
    # Always from scratch (ccache keeps the C compiles): on 2026-10-25 a build
    # on top of the last one's folder made an executable that couldn't import
    # encodings, and the clean one was quicker too (172 s against 253 s).
    shutil.rmtree(BUILD, ignore_errors=True)
    if LINUX:
        BUILD.mkdir(parents=True)
        env = dict(os.environ,
                   PATH=f"{VENV / 'bin'}{os.pathsep}{os.environ['PATH']}")
        jobs = os.cpu_count() or MAX_JOBS
    else:
        env = nuitka_environment()
        jobs = max(MIN_JOBS, min(MAX_JOBS, available_mb() // JOB_MEMORY_MB))
    print(f"{jobs} compile jobs for {available_mb()} MB free")
    run([venv_python(), "-m", "nuitka", "--onefile", f"--jobs={jobs}",
         "--assume-yes-for-downloads", "--include-package=buildapk",
         "--nofollow-import-to=buildapk.tests",
         "--nofollow-import-to=buildapk.build_elf",
         "--nofollow-import-to=buildapk.build_exe",
         # buildapk/build/: Nuitka's work and build_exe.py's Windows Python.
         "--nofollow-import-to=buildapk.build",
         f"--output-dir={BUILD}", f"--output-filename={OUTPUT.name}",
         str(ROOT / "buildApk.py")], cwd=BUILD, env=env)
    # Beside OUTPUT (the executable finds the project from its own folder),
    # not in its place yet.
    shutil.copy2(BUILD / OUTPUT.name, STAGED)
    print(f"{STAGED} ({STAGED.stat().st_size / 1e6:.1f} MB)")


def test() -> None:
    """The staged executable answers, and runs a light job of its own."""
    done = subprocess.run([str(STAGED), "--usage"], capture_output=True,
                          text=True, cwd=ROOT, check=False)
    if done.returncode or not done.stdout.startswith("examples:"):
        raise Failure(f"the executable didn't run (./{OUTPUT.name} left as "
                      "it was):\n" + done.stdout + done.stderr)
    print(done.stdout.splitlines()[0])
    if LINUX:
        # --usage alone there: the light run's AST needs clang-check to read
        # the PCH the NDK's clang wrote, another version than the PC's.
        return
    run([str(STAGED), "-xkb", "-N", "-a", "-o", "naturalorder"], cwd=ROOT)


def install() -> None:
    """The staged executable in OUTPUT's place."""
    os.replace(STAGED, OUTPUT)
    print(f"{OUTPUT} ({OUTPUT.stat().st_size / 1e6:.1f} MB)")


def main() -> int:
    parser = argparse.ArgumentParser(
        description=f"Compile buildApk into ./{OUTPUT.name} (Nuitka), for "
        "where it runs (native Termux, or the Linux PC).")
    parser.add_argument("-c", "--clean", action="store_true",
                        help="make the environment anew (the build always is)")
    parser.add_argument("--no-test", action="store_true",
                        help="don't run the executable afterwards")
    args = parser.parse_args()
    os.chdir(ROOT)
    if not LINUX and not NATIVE:
        if shutil.which("native") is None:
            print("build_elf: `native` is not on PATH (see ~/native-run)",
                  file=sys.stderr)
            return 1
        sys.stdout.flush()
        os.execvp("native", ["native", TERMUX_PYTHON,
                             "buildapk/build_elf.py", *sys.argv[1:]])
    if not LINUX:
        os.environ["PATH"] = f"{PREFIX}/bin:/system/bin:{os.environ['PATH']}"
    try:
        with step("env"):
            environment(args.clean)
        with step("build"):
            build()
        if not args.no_test:
            with step("test"):
                test()
        install()
    except Failure as failure:
        # Until 2026-10-25 a build was copied into place before its test, so
        # one that failed it (an executable that couldn't import encodings)
        # was what the worker ran: every run died after its first line.
        STAGED.unlink(missing_ok=True)
        print(f"\nbuild_elf: {failure}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

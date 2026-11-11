#!/usr/bin/env python3
"""Compiles buildApk into a Windows executable, ./buildApk.exe, from the Linux
PC: Nuitka with MinGW-w64 (--mingw64), run by Windows' Python under Wine.

    python3 buildapk/build_exe.py      # or ./buildApk.py --exe
    python3 buildapk/build_exe.py -c   # Wine's prefix and Python anew

Steps, all in buildapk/build/windows/ (gitignored), Wine's prefix in
~/.cache/qtmobilemedia/wine-prefix (PREFIX: never inside the project):
  python   python.org's Python for Windows (NuGet's "python" package, pinned
           and checked by SHA-256), with requirements-elf.txt's Nuitka;
  build    Nuitka --onefile --mingw64 (it downloads its MinGW-w64, winlibs,
           the first time);
  test     the .exe's --usage under Wine.
On Windows buildApk only says it builds on Termux or Linux (no Windows
presets yet), so the .exe is that answer for now (2026-11-10, the user's
request: "faz um --exe", "usa o mingw pro exe", "faz um buildexe mais
facil").
"""

from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(os.path.realpath(__file__)).parent.parent
WORK = ROOT / "buildapk" / "build" / "windows"
# Wine's prefix stays out of the source tree: its dosdevices hold z: -> / and
# a letter for each mounted disk, and Qt's qmlimportscanner walks the app's
# whole source folder following symlinks (its -exclude doesn't stop the
# descent), so CMake's configure scanned the entire filesystem and the backup
# disk (2026-11-10).
PREFIX = (Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache")
          / "qtmobilemedia" / "wine-prefix")
# 3.12: Nuitka refuses MinGW from Python 3.13 on ("cannot use '--mingw64'
# on Python version 3.13 or higher"), and the user chose MinGW. buildapk runs
# on 3.12 (checked 2026-11-10: it compiles, --usage, its tests).
PYTHON_VERSION = "3.12.10"
NUPKG_URL = ("https://api.nuget.org/v3-flatcontainer/python/"
             f"{PYTHON_VERSION}/python.{PYTHON_VERSION}.nupkg")
NUPKG_SHA256 = ("0eb85c2dfccccf1b17352de4c397f69194035b7d37149eacc16f1147"
                "d93de3b8")
PYTHON_DIR = WORK / "python"
PYTHON = PYTHON_DIR / "tools" / "python.exe"
STAMP = PYTHON_DIR / ".requirements-installed"
REQUIREMENTS = ROOT / "buildapk" / "requirements-elf.txt"
OUTPUT = ROOT / "buildApk.exe"
# Besides requirements-elf.txt's Nuitka: pefile, which reads the DLLs'
# imports in place of Nuitka's depends.exe (that one gives no output under
# Wine: "'depends.exe' failed to produce expected output"), and zstandard,
# so the onefile is compressed.
WINDOWS_EXTRA = ("pefile==2024.8.26", "zstandard==0.25.0")
# Tested before it takes OUTPUT's place (Wine wants the .exe ending).
STAGED = ROOT / "buildApk.new.exe"


class Failure(Exception):
    """A step failed; the message says which and why."""


def wine_environment() -> dict[str, str]:
    """Wine with a prefix of its own, quiet, without Mono or Gecko."""
    return dict(os.environ, WINEPREFIX=str(PREFIX),
                WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree,mshtml=")


def wine(*args: str, cwd: Path | None = None) -> None:
    """Windows' Python (or a .exe) under Wine; a Failure when it fails."""
    command = ["wine", *args]
    print("+", " ".join(command), flush=True)
    if subprocess.run(command, cwd=cwd, env=wine_environment(),
                      check=False).returncode:
        raise Failure(f"{Path(args[0]).name} failed (see above)")


def python(clean: bool) -> None:
    """Windows' Python, unpacked and checked, with Nuitka."""
    if clean:
        shutil.rmtree(WORK, ignore_errors=True)
        shutil.rmtree(PREFIX, ignore_errors=True)
    version = PYTHON_DIR / ".version"
    if PYTHON.exists() and (not version.exists() or
                            version.read_text().strip() != PYTHON_VERSION):
        shutil.rmtree(PYTHON_DIR)  # Another version's: anew.
    if not PYTHON.exists():
        WORK.mkdir(parents=True, exist_ok=True)
        package = WORK / "python.nupkg"
        print(f"downloading {NUPKG_URL}", flush=True)
        urllib.request.urlretrieve(NUPKG_URL, package)
        digest = hashlib.sha256(package.read_bytes()).hexdigest()
        if digest != NUPKG_SHA256:
            package.unlink()
            raise Failure(f"python.nupkg's SHA-256 is {digest}, not "
                          f"{NUPKG_SHA256}")
        with zipfile.ZipFile(package) as archive:
            archive.extractall(PYTHON_DIR, [name for name in archive.namelist()
                                            if name.startswith("tools/")])
        package.unlink()
        version.write_text(f"{PYTHON_VERSION}\n")
    if STAMP.exists() and STAMP.stat().st_mtime >= REQUIREMENTS.stat().st_mtime:
        print("(Windows' Python is up to date with requirements-elf.txt)")
        return
    wine(str(PYTHON), "-m", "pip", "install", "-q", "-r", str(REQUIREMENTS),
         *WINDOWS_EXTRA)
    STAMP.touch()


def build() -> None:
    """Nuitka with MinGW-w64, into STAGED."""
    out = WORK / "nuitka"
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    wine(str(PYTHON), "-m", "nuitka", "--onefile", "--mingw64",
         f"--jobs={os.cpu_count() or 4}", "--assume-yes-for-downloads",
         "--experimental=force-dependencies-pefile",
         "--include-package=buildapk",
         "--nofollow-import-to=buildapk.tests",
         "--nofollow-import-to=buildapk.build_elf",
         "--nofollow-import-to=buildapk.build_exe",
         # buildapk/build/ holds this very Python (and Nuitka's work).
         "--nofollow-import-to=buildapk.build",
         f"--output-dir={out}", "--output-filename=buildApk.exe",
         str(ROOT / "buildApk.py"), cwd=out)
    shutil.copy2(out / "buildApk.exe", STAGED)


def test() -> None:
    """The staged .exe answers --usage under Wine."""
    done = subprocess.run(["wine", str(STAGED), "--usage"],
                          capture_output=True, text=True, errors="replace",
                          cwd=ROOT, env=wine_environment(), check=False)
    if done.returncode or "examples:" not in done.stdout:
        raise Failure("the .exe didn't run (./buildApk.exe left as it "
                      "was):\n" + done.stdout + done.stderr)
    print(done.stdout.strip().splitlines()[0])


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Compile buildApk into ./buildApk.exe (Nuitka, MinGW-w64, "
        "under Wine).")
    parser.add_argument("-c", "--clean", action="store_true",
                        help="Wine's prefix and Windows' Python anew")
    args = parser.parse_args()
    if sys.platform != "linux" or shutil.which("wine") is None:
        print("build_exe: it runs on the Linux PC, with Wine (sudo dnf "
              "install wine)", file=sys.stderr)
        return 1
    os.chdir(ROOT)
    try:
        print("\n==> python", flush=True)
        python(args.clean)
        print("\n==> build", flush=True)
        build()
        print("\n==> test", flush=True)
        test()
        os.replace(STAGED, OUTPUT)
    except Failure as failure:
        STAGED.unlink(missing_ok=True)
        print(f"\nbuild_exe: {failure}", file=sys.stderr)
        return 1
    print(f"\n{OUTPUT} ({OUTPUT.stat().st_size / 1e6:.1f} MB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

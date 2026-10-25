"""What every step uses: Termux's paths, running a command, the free memory."""

from __future__ import annotations

import os
import subprocess
import sys
import time
from collections.abc import Callable
from collections.abc import Generator
from contextlib import contextmanager
from pathlib import Path


# Parallel compile jobs: one per this much free memory, within these bounds
# (see build_jobs()).
JOB_MEMORY_MB = 700


MIN_JOBS, MAX_JOBS = 2, 4


PREFIX = "/data/data/com.termux/files/usr"


TERMUX_HOME = "/data/data/com.termux/files/home"


# Termux's tools first: am and termux-battery-status call
# getprop, which breaks when the container's /bin comes first.
TERMUX_PATH = f"PATH={PREFIX}/bin:/system/bin"


# The JDK Gradle and androiddeployqt run on (JAVA_HOME): Termux's openjdk-25,
# the LTS the cloud build uses too, while Termux's default java stays 21 for
# its other projects. The APK's Java target is still 17 (Qt's template).
JDK = Path(f"{PREFIX}/lib/jvm/java-25-openjdk")


class Failure(Exception):
    """A step failed; the message says which and why."""


@contextmanager
def step(name: str) -> Generator[None, None, None]:
    """Prints the step's name, then how long it took."""
    print(f"\n==> {name}", flush=True)
    start = time.monotonic()
    yield
    print(f"==> {name}: {time.monotonic() - start:.1f} s", flush=True)


def stream(args: list[str],
           show: Callable[[str], bool] = lambda _: True,
           cwd: Path | None = None) -> tuple[int, list[str]]:
    """Runs args, printing the lines `show` accepts; returns code and output."""
    lines: list[str] = []
    with subprocess.Popen(args, cwd=cwd, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True,
                          errors="replace") as proc:
        assert proc.stdout is not None
        for line in proc.stdout:
            lines.append(line)
            if show(line):
                print(line, end="", flush=True)
    return proc.returncode, lines


def capture(args: list[str], timeout: float = 60) -> tuple[int, str]:
    """Runs args quietly; returns code and output (code 124 on timeout)."""
    try:
        done = subprocess.run(args, capture_output=True, text=True,
                              errors="replace", timeout=timeout, check=False)
    except subprocess.TimeoutExpired:
        return 124, ""
    return done.returncode, done.stdout + done.stderr


# The compiled buildApk (Nuitka, buildapk/build_elf.py), at the project root:
# Termux's bionic, so it runs only natively; the container keeps the .py.
ELF = Path("buildApk-termux")
PACKAGE_DIR = Path("buildapk")


def compiled() -> bool:
    """Whether this runs from the ELF (Nuitka sets __compiled__)."""
    return "__compiled__" in globals()


def running_natively() -> bool:
    """Whether this is Termux's Python (or the ELF, which runs only there)
    rather than the container's. Not sys.prefix alone: in the ELF it is the
    folder it unpacks into."""
    return compiled() or sys.prefix.startswith(PREFIX)


def native_python() -> str:
    """Termux's Python by its path: natively, or handed to `native`. Not
    sys.executable, which in the ELF is the ELF itself."""
    return f"{PREFIX}/bin/python3"


def worker_command() -> list[str]:
    """How the worker runs: the ELF that runs this, or the one at the root
    when it is newer than buildApk.py and every buildapk/**/*.py (an older one
    would run stale build logic unseen), else Python."""
    if compiled():
        return [os.path.realpath(sys.argv[0])]
    if ELF.exists():
        built = ELF.stat().st_mtime
        # What the ELF holds: not the tests, nor build_elf.py, which it
        # leaves out (an edit there didn't make it stale).
        sources = [Path("buildApk.py"),
                   *(path for path in PACKAGE_DIR.rglob("*.py")
                     if "tests" not in path.parts and
                     path.name != "build_elf.py")]
        if all(path.stat().st_mtime <= built for path in sources):
            return [f"./{ELF}"]
    return [native_python(), "buildApk.py"]


def native(*args: str) -> list[str]:
    """A command for native Termux (as it is, when already there)."""
    return list(args) if running_natively() else ["native", *args]


def termux(*args: str) -> list[str]:
    """A native command with Termux's PATH."""
    return native("env", TERMUX_PATH, *args)


def available_mb() -> int:
    """MemAvailable from /proc/meminfo, in MB (0 if unreadable)."""
    try:
        for line in Path("/proc/meminfo").read_text().splitlines():
            if line.startswith("MemAvailable:"):
                return int(line.split()[1]) // 1024
    except OSError:
        pass
    return 0


def build_jobs() -> int:
    """Compile jobs for the free memory: Ninja's default of ten let Android's
    low-memory killer take Termux down mid-build (2026-10-16)."""
    return max(MIN_JOBS, min(MAX_JOBS, available_mb() // JOB_MEMORY_MB))

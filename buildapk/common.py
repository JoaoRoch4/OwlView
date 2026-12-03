"""What every step uses: Termux's paths, running a command, the free memory."""

from __future__ import annotations

import os
import shutil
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


# On the PC: the presets pc-* read these (CLAUDE.md, "The Fedora PC"); the
# graphical session loads the file, a shell or SSH doesn't.
PC_ENVIRONMENT = Path.home() / ".config/environment.d/qtmediaplayer.conf"


# On the PC apksigner is in the SDK's build-tools, not on PATH: the version the
# presets pin (QT_ANDROID_SDK_BUILD_TOOLS_REVISION).
PC_BUILD_TOOLS = "37.0.0"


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
    except FileNotFoundError:  # Termux:API's tools, say, on the PC.
        return 127, f"{args[0]}: not found"
    return done.returncode, done.stdout + done.stderr


# The compiled buildApk (Nuitka, buildapk/build_elf.py), at the project root:
# Termux's bionic, so it runs only natively, the container keeps the .py; the
# Linux PC's is glibc's (see elf()).
ELF = Path("buildApk-termux")
LINUX_ELF = Path("buildApk-linux")
PACKAGE_DIR = Path("buildapk")


def compiled() -> bool:
    """Whether this runs from the ELF (Nuitka sets __compiled__)."""
    return "__compiled__" in globals()


def android() -> bool:
    """Whether this runs on Android itself rather than on a Linux (the
    Fedora container, or the PC): Android has no /etc/os-release (its /etc
    is /system/etc's), Fedora has, whatever Python looks."""
    return not Path("/etc/os-release").exists()


def running_natively() -> bool:
    """Whether this is native Termux (its Python, any of them, or its ELF)
    rather than the container or the PC. Not by sys.prefix: in the ELF it is
    the folder it unpacks into; uv's Python in the container gives its real
    path, the rootfs under Termux's PREFIX (2026-12-03: the container was
    taken for Termux); and Termux's own 3.15 lives in ~/python-3.15."""
    return android() and Path(PREFIX).is_dir()


def on_pc() -> bool:
    """Whether this runs on the Fedora PC rather than on the phone: no
    Termux under it (natively or in its Fedora container, which sees Termux's
    folders too) and no `native` to reach it. There every command runs here
    as it is, with the presets pc-* (2026-11-10, the user's request: "faça o
    buildapk saber quando ele não está no termux para não dar erro de
    native")."""
    return (not running_natively() and not Path(PREFIX).is_dir() and
            shutil.which("native") is None)


def on_windows() -> bool:
    """Whether this PC runs Windows rather than Linux (the user's dual boot,
    2026-11-10: "faça ele diferenciar win de lin"). The presets pc-* are
    Linux's (host triplet x64-linux, Qt's gcc_64, /opt/Qt), and the run
    itself uses tail -F, sessions and process groups: none of it is there on
    Windows."""
    return sys.platform == "win32"


def system() -> str:
    """Where this runs, in words: Termux, Linux or Windows."""
    if not on_pc():
        return "Termux"
    return "Windows" if on_windows() else "Linux"


def user_home() -> str:
    """The home holding ~/.android's keys and ~/.gradle: Termux's on the
    phone (also seen from the container), the PC's own there."""
    return str(Path.home()) if on_pc() else TERMUX_HOME


def load_pc_environment() -> None:
    """On the PC, PC_ENVIRONMENT's variables where the environment lacks
    them, and the SDK's build-tools (apksigner) on PATH."""
    if not on_pc():
        return
    try:
        lines = PC_ENVIRONMENT.read_text(encoding="utf-8").splitlines()
    except OSError:
        lines = []
    for line in lines:
        line = line.strip()
        if line and not line.startswith("#") and "=" in line:
            name, value = line.split("=", 1)
            os.environ.setdefault(name.strip(),
                                  os.path.expandvars(value.strip()))
    sdk = os.environ.get("ANDROID_HOME")
    if sdk:
        tools = Path(sdk, "build-tools", PC_BUILD_TOOLS)
        os.environ["PATH"] = os.pathsep.join(
            [str(tools), str(Path(sdk, "platform-tools")),
             os.environ.get("PATH", "")])


def native_python() -> str:
    """Termux's Python by its path: natively, or handed to `native`. Not
    sys.executable, which in the ELF is the ELF itself. On the PC, this
    one."""
    return sys.executable if on_pc() else f"{PREFIX}/bin/python3"


def elf() -> Path:
    """The compiled buildApk for this machine: Termux's, or the Linux
    PC's."""
    return LINUX_ELF if on_pc() else ELF


def script_python() -> str:
    """A Python for buildapk/build_elf.py and build_exe.py: not the ELF's
    sys.executable (the ELF itself)."""
    if not compiled():
        return sys.executable
    return (shutil.which("python3") or "python3") if on_pc() else \
        native_python()


def worker_command() -> list[str]:
    """How the worker runs: the ELF that runs this, or the one at the root
    when it is newer than buildApk.py and every buildapk/**/*.py (an older one
    would run stale build logic unseen), else Python."""
    if compiled():
        return [os.path.realpath(sys.argv[0])]
    compiled_here = elf()
    if compiled_here.exists() and not on_windows():
        built = compiled_here.stat().st_mtime
        # What the ELF holds: not the tests, nor build_elf.py, which it
        # leaves out (an edit there didn't make it stale).
        # Nor buildapk/build/ (Nuitka's work, build_exe.py's Windows Python)
        # and the venvs: other programs' Python, not buildApk's.
        sources = [Path("buildApk.py"),
                   *(path for path in PACKAGE_DIR.rglob("*.py")
                     if not {"tests", "build"} & set(path.parts) and
                     not any(part.startswith(".venv")
                             for part in path.parts) and
                     path.name not in ("build_elf.py", "build_exe.py"))]
        if all(path.stat().st_mtime <= built for path in sources):
            return [f"./{compiled_here}"]
    return [native_python(), "buildApk.py"]


def native(*args: str) -> list[str]:
    """A command for native Termux (as it is, when already there or on
    the PC)."""
    if running_natively() or on_pc():
        return list(args)
    return ["native", *args]


def termux(*args: str) -> list[str]:
    """A native command with Termux's PATH (on the PC, the PC's: through
    env all the same, since callers put NAME=value first)."""
    if on_pc():
        return ["env", *args]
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
    low-memory killer take Termux down mid-build (2026-10-16). On the PC,
    one per thread."""
    if on_pc():
        return os.cpu_count() or MAX_JOBS
    return max(MIN_JOBS, min(MAX_JOBS, available_mb() // JOB_MEMORY_MB))

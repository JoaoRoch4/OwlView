#!/usr/bin/env python3
"""Builds the APK from the C++ and QML sources and updates it on the phone.

With --termux it builds the app for Termux:X11 instead (preset termux, in
build-termux/: Termux's own Qt, as a Linux app) and opens it there with
run-termux.sh; sign and install don't apply.

Steps, each timed:
  boost      unless --no-boost, for the steps up to the build: battery saver
             off and ColorOS's high performance mode on; the apps running
             force-stopped and suspended (pm suspend), but for Termux, the
             security and VPN apps, the home screen, the keyboard and what
             plays sound; cached processes killed. Undone afterwards (step
             unboost), even on failure; a run that dies leaves
             .buildApk-boost.json, which the next run (or --unfreeze) undoes;
  clean      with --clean, or when the build dir was configured with another
             toolchain than the preset's (CMake ignores a new one on an
             existing cache);
  vcpkg      vcpkg.json's libraries, built by Termux's vcpkg for the preset's
             triplet (arm64-android36 with the NDK; arm64-termux for --termux)
             into <build dir>/vcpkg_installed, when the manifest or the preset
             changed since the last install.
             The preset's toolchain (vcpkg.cmake) runs the same install at
             every CMake run, but only into a log file: here it shows, and
             CMake then finds everything installed;
  configure  cmake --preset <preset>, only when there is no CMake cache yet or
             CMakePresets.json changed since (ninja reruns CMake by itself when
             a CMakeLists.txt, vcpkg.json or vcpkg-configuration.json changes);
  java       for the APK: the JDK (java -version, JAVA_HOME), the Gradle
             wrapper's version, the Maven repositories and libraries of
             android/build.gradle, and Gradle's settings as they apply
             (~/.gradle/gradle.properties wins over the project's);
  build      cmake --build --preset <preset>: C++, QML and, for the APK,
             androiddeployqt and Gradle (target apk). Retried once when ld.lld
             dies with Android's random "Pointer tag ... was truncated" abort.
             When Gradle fails, the end of its daemon's log too (the JVM's own
             errors land there);
  maven      with --verbose: the Maven libraries as Gradle resolved them,
             versions and what pulled each in, into logs/maven-<preset>.txt;
  lint       the checks, in this script (lint.py and cmake/checks.py until
             2026-10-25): qmllint (untyped QML fails too), clangd --check,
             clang-tidy and clang-check --analyze on every file (those that
             changed: the rest keep their result); a finding stops the run,
             nothing is installed. --no-check skips it; --ast, --ir, --asm
             and --doc also write each source's AST as text, LLVM IR,
             assembly, or the API by Doxygen. --check-only runs this step
             alone, on the build dir as it is, and --only narrows it. Before
             all of it, in the container: pyright in strict mode on the
             project's Python (pyrightconfig.json);
  sign       apksigner with the release key (Termux's
             ~/.android/release.keystore, its password in release.pass);
  install    adb install -r, to the phone over wireless debugging, connecting
             Termux's adb when it isn't (see adb_serial); without adb, pm
             install through rish (Shizuku).
             Never Android's installer, which calls Play Protect: with neither,
             the script stops;
  open       am start; with --termux, run-termux.sh on Termux:X11.

With --max-optimization it builds from the presets android-max or termux-max
(ThinLTO, -O3, tuned for the phone's cores) in build-max/ or
build-termux-max/, leaving the everyday build dir and its compile database
alone; the first such build compiles everything.

All of it runs in native Termux. Started in the Fedora container, it connects
adb there first (the port prompt needs this terminal; the connection, made on
the adb server both sides share, stays), then runs itself again through
`native`, which maps the current directory into the rootfs and passes the
arguments as they are.

With --cloud the phone doesn't build: GitHub Actions does
(.github/workflows/build-apk.yml, preset android-ci), and this script, in the
container where gh is, waits for the run of GitHub's main, downloads its
unsigned APK into build-cloud/, then signs it on the phone with the release
key, installs and opens it.

Every run's whole output also goes to logs/buildApk-<preset>-<date>.log (the
newest 20 are kept). --verbose puts Gradle at info (each Maven download is
logged), with every deprecation and whole stack traces.

Usage: ./buildApk.py [-txcnrlbufpgNasidkve] [-P PORT] [-j N] [-o TEXT]...
Every option has a letter, and the letters combine (-bxl); ./buildApk.py
--usage lists them with examples.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import io
import json
import os
import re
import shlex
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
from collections.abc import Callable, Generator
from contextlib import contextmanager
from dataclasses import dataclass
from pathlib import Path
from typing import TextIO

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

PACKAGE = "com.example.qtmediaplayer"
# The manifest's activity since Open with (2026-10-18), a QtActivity subclass.
ACTIVITY = f"{PACKAGE}/.PlayerActivity"
# The release key (2026-10-25, the user's request; the debug key until then).
# Both files stay in Termux's home, mode 600, never in a repository; the user
# keeps a copy of the keystore: without it the app can never be updated.
KEYSTORE = f"{TERMUX_HOME}/.android/release.keystore"
KEYSTORE_PASS = f"{TERMUX_HOME}/.android/release.pass"
KEY_ALIAS = "release"
# What adb and pm print for an APK signed with another key than the
# installed app's (the first release-signed install over a debug-signed app).
OTHER_KEY = "INSTALL_FAILED_UPDATE_INCOMPATIBLE"
# In Download so that rish's shell can read it.
SHARED_APK = Path("/storage/emulated/0/Download/_qtmediaplayer.apk")

VCPKG_INPUTS = ("vcpkg.json", "vcpkg-configuration.json", "CMakePresets.json",
                "triplets/arm64-android36.cmake", "ports/ffmpeg/build.sh.in",
                "ports/ffmpeg/portfile.cmake")
# run-termux.sh's log, in Termux's $TMPDIR (the container's /tmp too).
TERMUX_LOG = Path(f"{PREFIX}/tmp/qtmediaplayer.log")
PREVIEW_LOG = Path(f"{PREFIX}/tmp/qmlpreview.log")  # qml-preview.sh's.

# Battery temperature above which no build starts: the user's choice on
# 2026-10-16 (it was 42), so in practice ColorOS's own thermal limits rule. A
# lithium battery ages fast above about 60 °C, and the phone shuts down first.
HOT_CELSIUS = 90.0
MDNS_ADB_PORT = "5038"  # A Fedora adb server of its own, for mDNS only.

# The boost (see boost()): what it froze and the power settings it changed,
# kept until restored, so a run that dies is undone by the next one.
BOOST_STATE = Path(".buildApk-boost.json")
# Never frozen: Termux and what it needs, the user's security and VPN apps,
# this app. The home screen, the keyboard and whatever plays sound are kept
# too, found at run time.
KEEP_PREFIXES = (
    "com.termux", "io.github.swiftstagrime.termuxrunner",
    "com.maazm7d.termuxhub", "moe.shizuku.", "com.anthropic.",
    "ch.protonvpn.", "proton.android.", "com.x8bit.bitwarden",
    "call.blacklist.", "com.microsoft.windowsintune.", PACKAGE,
    # Every app's WebView: suspending it breaks pages inside other apps.
    "com.google.android.webview", "com.android.webview",
    "com.google.android.trichromelibrary",
    # Messages must keep arriving during a build.
    "com.whatsapp", "org.telegram.", "org.thoughtcrime.securesms",
    # Mail: a force-stopped app gets no push until it is opened again.
    "com.microsoft.office.outlook", "com.google.android.gm", "ch.protonmail.",
    # 2FA codes may be needed meanwhile.
    "com.azure.authenticator", "com.google.android.apps.authenticator2",
)
# System apps worth freezing besides the user's own (pm list packages -3).
HEAVY_SYSTEM_APPS = (
    "com.android.chrome", "com.google.android.youtube",
    "com.google.android.apps.youtube.music",
)
# Frozen whenever installed, running or not, so they can't start mid-build
# (the user's request: every Firefox).
ALWAYS_FREEZE = (
    "org.mozilla.firefox", "org.mozilla.firefox_beta", "org.mozilla.fenix",
    "org.mozilla.focus",
)


class Failure(Exception):
    """A step failed; the message says which and why."""


@dataclass(frozen=True)
class Target:
    """A configure preset of CMakePresets.json and its build directory."""

    preset: str
    build_dir: Path
    parts: str  # What its build step builds, for the step's name.

    @property
    def cache(self) -> Path:
        return self.build_dir / "CMakeCache.txt"

    @property
    def vcpkg_installed(self) -> Path:
        """Where vcpkg.cmake installs the manifest (${CMAKE_BINARY_DIR})."""
        return self.build_dir / "vcpkg_installed"

    @property
    def vcpkg_stamp(self) -> Path:
        return self.vcpkg_installed / ".buildApk-installed"

    @property
    def unsigned_apk(self) -> Path:
        return (self.build_dir / "android-build/build/outputs/apk/release/"
                "android-build-release-unsigned.apk")

    @property
    def signed_apk(self) -> Path:
        return self.build_dir / "android-build/MediaPlayerApp-signed.apk"


APK = Target("android", Path("build"), "C++, QML, Gradle")
TERMUX = Target("termux", Path("build-termux"), "C++, QML")
APK_MAX = Target("android-max", Path("build-max"), "C++, QML, Gradle")
TERMUX_MAX = Target("termux-max", Path("build-termux-max"), "C++, QML")
TERMUX_PREVIEW = Target("termux-preview", Path("build-termux-preview"),
                        "C++, QML")
# --cloud: the APK GitHub Actions built (.github/workflows/build-apk.yml), its
# artifact downloaded where unsigned_apk looks.
CLOUD = Target("android-ci-max", Path("build-cloud"), "GitHub Actions")
WORKFLOW = "build-apk.yml"
ARTIFACT = "MediaPlayerApp-unsigned"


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


def running_natively() -> bool:
    """Whether this is Termux's Python rather than the container's."""
    return sys.prefix.startswith(PREFIX)


def native(*args: str) -> list[str]:
    """A command for native Termux (as it is, when already there)."""
    return list(args) if running_natively() else ["native", *args]


def termux(*args: str) -> list[str]:
    """A native command with Termux's PATH."""
    return native("env", TERMUX_PATH, *args)


def check_temperature(force: bool) -> None:
    """Refuses to start when the phone is hot, unless forced."""
    code, out = capture(termux("termux-battery-status"), timeout=30)
    try:
        celsius = float(json.loads(out)["temperature"])
    except (ValueError, KeyError, TypeError):
        print(f"(no battery temperature: termux-battery-status gave {code})")
        return
    print(f"Battery at {celsius:.1f} °C")
    if celsius >= HOT_CELSIUS and not force:
        raise Failure(f"the phone is at {celsius:.1f} °C: let it cool down, "
                      "or pass --force")


def preset(target: Target) -> dict:
    """The target's configure preset from CMakePresets.json, with what it
    inherits (cacheVariables and environment merged, its own last)."""
    presets = json.loads(Path("CMakePresets.json").read_text(encoding="utf-8"))
    by_name = {found["name"]: found for found in presets["configurePresets"]}

    def resolve(name: str) -> dict:
        if name not in by_name:
            raise Failure(f"CMakePresets.json has no configure preset "
                          f"{name!r}")
        found = by_name[name]
        parents = found.get("inherits", [])
        merged: dict = {}
        for parent in [parents] if isinstance(parents, str) else parents:
            merged = merge(merged, resolve(parent))
        return merge(merged, found)

    def merge(base: dict, over: dict) -> dict:
        result = {**base, **over}
        for key in ("cacheVariables", "environment"):
            result[key] = {**base.get(key, {}), **over.get(key, {})}
        return result

    return resolve(target.preset)


def cached(target: Target, name: str) -> str | None:
    """A variable's value in the target's CMake cache; None without one."""
    if not target.cache.exists():
        return None
    for line in target.cache.read_text(encoding="utf-8",
                                       errors="replace").splitlines():
        if line.startswith(f"{name}:") and "=" in line:
            return line.split("=", 1)[1]
    return None


def clean(target: Target, asked: bool) -> None:
    """Deletes the build dir when asked, or when its toolchain isn't the
    preset's."""
    folder = target.build_dir
    toolchain = preset(target)["cacheVariables"].get("CMAKE_TOOLCHAIN_FILE")
    old = cached(target, "CMAKE_TOOLCHAIN_FILE")
    if not asked:
        if old is None or old == toolchain:
            return
        print(f"\n{folder}/ was configured with the toolchain {old}, and the "
              f"preset now has {toolchain}: CMake keeps the old one on an "
              f"existing cache, so {folder}/ starts over", flush=True)
    with step("clean"):
        if stream(native("rm", "-rf", str(folder)))[0] != 0:
            raise Failure(f"could not remove {folder}/")


def vcpkg_install(target: Target) -> None:
    """vcpkg.json's libraries for the preset's triplet, when needed."""
    if not Path("vcpkg.json").exists():
        return
    settings = preset(target)
    variables = settings["cacheVariables"]
    # CMAKE_TOOLCHAIN_FILE is <vcpkg>/scripts/buildsystems/vcpkg.cmake.
    root = Path(variables["CMAKE_TOOLCHAIN_FILE"]).parents[2]
    vcpkg = root / "vcpkg"
    triplet = variables["VCPKG_TARGET_TRIPLET"]
    host = variables["VCPKG_HOST_TRIPLET"]
    # A CMake list: the project's triplets/ and Termux's ~/vcpkg-triplets.
    source = Path(__file__).resolve().parent
    overlays = [Path(folder.replace("${sourceDir}", str(source)))
                for folder in variables["VCPKG_OVERLAY_TRIPLETS"].split(";")]
    # The project's own ports (ports/ffmpeg: FFmpeg with NEON assembly).
    ports = [Path(folder.replace("${sourceDir}", str(source)))
             for folder in variables.get("VCPKG_OVERLAY_PORTS", "").split(";")
             if folder]
    if not vcpkg.exists():
        raise Failure(f"no vcpkg at {vcpkg} (Termux's, built from source: "
                      "vcpkg_bootstrap in ~/.termux_env.sh)")
    for name in (triplet, host):
        if not any((folder / f"{name}.cmake").exists()
                   for folder in (*overlays, root / "triplets",
                                  root / "triplets" / "community")):
            raise Failure(f"no vcpkg triplet {name}: neither in "
                          f"{', '.join(map(str, overlays))} "
                          f"nor among vcpkg's own")
    inputs = [Path(name) for name in VCPKG_INPUTS if Path(name).exists()]
    stamp = target.vcpkg_stamp
    if (stamp.exists() and
            all(stamp.stat().st_mtime >= path.stat().st_mtime
                for path in inputs)):
        print("\n==> vcpkg: installed (vcpkg.json, vcpkg-configuration.json "
              "and the preset unchanged since)")
        return
    environment = [f"{name}={value}" for name, value
                   in settings.get("environment", {}).items()]
    # vcpkg builds nproc + 1 jobs at once (9 here): as many as the build's,
    # for the memory (Android's low-memory killer).
    environment.append(f"VCPKG_MAX_CONCURRENCY={build_jobs()}")
    with step(f"vcpkg ({triplet})"):
        code, _ = stream(termux(
            *environment, str(vcpkg), "install", f"--vcpkg-root={root}",
            f"--triplet={triplet}", f"--host-triplet={host}",
            *(f"--overlay-triplets={folder}" for folder in overlays),
            *(f"--overlay-ports={folder}" for folder in ports),
            "--x-wait-for-lock",
            f"--x-install-root={target.vcpkg_installed}"))
        if code != 0:
            raise Failure("vcpkg install failed (see the output above)")
    stamp.touch()


def configure(target: Target) -> None:
    """cmake --preset, when there is no cache yet or the preset changed."""
    if (target.cache.exists() and target.cache.stat().st_mtime >=
            Path("CMakePresets.json").stat().st_mtime):
        print(f"\n==> configure: {target.build_dir}/ is configured (ninja "
              "reruns CMake when a CMakeLists.txt or the vcpkg manifest "
              "changes)")
        return
    with step("configure"):
        if stream(native("cmake", "--preset", target.preset))[0] != 0:
            raise Failure(f"cmake --preset {target.preset} failed")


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


def build(target: Target, jobs: int | None = None) -> None:
    """C++ and QML, and for the APK androiddeployqt and Gradle, up to the
    unsigned APK; `jobs` compile jobs (--jobs), else as memory allows."""
    jobs = jobs or build_jobs()
    print(f"\n({jobs} compile jobs, {available_mb()} MB free)")
    command = native("cmake", "--build", "--preset", target.preset,
                     "-j", str(jobs))
    with step(f"build ({target.parts})"):
        code, lines = stream(command)
        if code != 0 and any("Pointer tag" in line for line in lines):
            print("\nld.lld hit Android's random 'Pointer tag' abort; "
                  "building again", flush=True)
            code, lines = stream(command)
        if code != 0:
            if uses_gradle(target) and any("gradle" in line.lower()
                                           for line in lines[-200:]):
                gradle_daemon_tail()
            raise Failure("the build failed (see the output above)")


# The Java side of the APK's build (2026-10-25, the user's request: more logs,
# Gradle and Maven above all). androiddeployqt runs gradlew with nothing but
# assembleRelease (--info only when it runs --verbose itself), so Gradle's
# settings go in through GRADLE_OPTS as -D properties, which need no
# reconfigure.
GRADLE_HOME = Path(f"{TERMUX_HOME}/.gradle")
# A Maven coordinate in android/build.gradle: classpath, implementation, api,
# platform(...).
MAVEN_LINE = re.compile(r"""^\s*(classpath|implementation|api)\s*\(?\s*"""
                        r"""(?:platform\()?['"]([^'"\s]+:[^'"\s]+)['"]""", re.M)
REPOSITORY = re.compile(r"^\s*(google\(\)|mavenCentral\(\)|maven\s*\{[^}]*\})",
                        re.M)
# Gradle's settings worth seeing, as they apply: ~/.gradle/gradle.properties
# wins over the project's (androiddeployqt's copy of Qt's template).
GRADLE_KEYS = ("org.gradle.jvmargs", "org.gradle.workers.max",
               "org.gradle.parallel", "org.gradle.caching",
               "org.gradle.configuration-cache", "org.gradle.daemon.idletimeout",
               "kotlin.compiler.execution.strategy",
               "android.aapt2FromMavenOverride")
# --verbose: Gradle at info (each Maven download is logged then), every
# deprecation, and whole stack traces.
VERBOSE_GRADLE = ("-Dorg.gradle.logging.level=info",
                  "-Dorg.gradle.warning.mode=all",
                  "-Dorg.gradle.logging.stacktrace=all")
LOGS = Path("logs")  # One file per run (gitignored), the newest RUN_LOGS kept.
RUN_LOGS = 20


def uses_gradle(target: Target) -> bool:
    return "Gradle" in target.parts


def gradle_properties(path: Path) -> dict[str, str]:
    """A .properties file's key=value lines; {} when there is none."""
    try:
        text = path.read_text(errors="replace")
    except OSError:
        return {}
    pairs: dict[str, str] = {}
    for line in text.splitlines():
        line = line.strip()
        if line and not line.startswith(("#", "!")) and "=" in line:
            key, value = line.split("=", 1)
            pairs[key.strip()] = value.strip()
    return pairs


def java_report(target: Target, verbose: bool) -> None:
    """What the Java side builds with: the JDK, Gradle, the Maven
    repositories and libraries, and Gradle's settings as they apply."""
    with step("java"):
        java_home = os.environ.get("JAVA_HOME", "")
        java = str(Path(java_home, "bin/java")) if java_home else "java"
        print(f"JAVA_HOME={java_home or '(unset: the default java)'}")
        _, out = capture([java, "-version"], timeout=60)
        for line in out.strip().splitlines():
            print(f"  {line}")
        wrapper = gradle_properties(
            Path("android/gradle/wrapper/gradle-wrapper.properties"))
        url = wrapper.get("distributionUrl", "").replace("\\:", ":")
        print(f"gradle: {url.rsplit('/', 1)[-1] or '(no wrapper)'}")
        gradle_file = Path("android/build.gradle").read_text(errors="replace")
        repositories = sorted(set(REPOSITORY.findall(gradle_file)))
        print(f"maven repositories: {', '.join(repositories) or '(none)'}")
        for kind, coordinate in MAVEN_LINE.findall(gradle_file):
            print(f"  {kind:<14} {coordinate}")
        project = gradle_properties(target.build_dir /
                                    "android-build/gradle.properties")
        user = gradle_properties(GRADLE_HOME / "gradle.properties")
        print("gradle settings (~/.gradle wins over the project's):")
        for key in GRADLE_KEYS:
            if key in user:
                print(f"  {key}={user[key]}  (~/.gradle)")
            elif key in project:
                print(f"  {key}={project[key]}  (project)")
        if verbose:
            print(f"GRADLE_OPTS={os.environ.get('GRADLE_OPTS', '')}")


def gradle_daemon_tail(lines: int = 40) -> None:
    """The end of the newest Gradle daemon log: the JVM's own errors (out of
    memory, a crash) land there, not in the build's output."""
    logs = sorted(GRADLE_HOME.glob("daemon/*/daemon-*.out.log"),
                  key=lambda path: path.stat().st_mtime)
    if not logs:
        return
    print(f"\n==> {logs[-1]} (its last {lines} lines)")
    text = logs[-1].read_text(errors="replace").splitlines()
    for line in text[-lines:]:
        print(f"  {line}")


def maven_tree(target: Target) -> None:
    """--verbose: the Maven libraries as Gradle resolved them, every
    version and what pulled it in, into logs/; the direct ones shown."""
    out = LOGS / f"maven-{target.preset}.txt"
    with step("maven (resolved libraries)"):
        code, lines = stream(
            ["./gradlew", "-q", "--no-configuration-cache", "dependencies",
             "--configuration", "releaseRuntimeClasspath"],
            show=lambda line: line.startswith(("+--- ", "\\--- ")),
            cwd=target.build_dir / "android-build")
        LOGS.mkdir(exist_ok=True)
        out.write_text("".join(lines))
        print(f"the whole tree: {out}")
        if code != 0:
            raise Failure("gradlew dependencies failed (see above)")


_logging: dict[str, TextIO] = {}  # The run log and the streams before it.


def stop_logging() -> None:
    """Back to the plain streams; the run log closed (the worker goes on)."""
    if "log" not in _logging:
        return
    sys.stdout.flush()
    sys.stderr.flush()
    sys.stdout, sys.stderr = _logging["stdout"], _logging["stderr"]
    _logging.pop("log").close()


class Tee(io.TextIOBase):
    """A text stream that also goes to a log file."""

    def __init__(self, stream_: TextIO, log: TextIO) -> None:
        super().__init__()
        self._stream = stream_
        self._log = log

    def write(self, s: str) -> int:
        self._log.write(s)
        return self._stream.write(s)

    def flush(self) -> None:
        self._log.flush()
        self._stream.flush()

    def isatty(self) -> bool:
        return self._stream.isatty()


def log_this_run(target: Target, path: Path | None = None,
                 fresh: bool = True) -> Path:
    """Everything this run prints, also into its log (logs/, or --log-file);
    old ones go. The front (see launch) starts the file and the worker,
    handed its path (--run-log), goes on in it: one log per run."""
    LOGS.mkdir(exist_ok=True)
    if path is None:
        stamp = time.strftime("%Y%m%d-%H%M%S")
        path = LOGS / f"buildApk-{target.preset}-{stamp}.log"
    path.parent.mkdir(parents=True, exist_ok=True)
    log = path.open("w" if fresh else "a", encoding="utf-8", errors="replace")
    _logging.update(log=log, stdout=sys.stdout, stderr=sys.stderr)
    sys.stdout = Tee(sys.stdout, log)
    sys.stderr = Tee(sys.stderr, log)
    runs = sorted(LOGS.glob("buildApk-*.log"), key=lambda p: p.stat().st_mtime)
    for old in runs[:-RUN_LOGS]:
        old.unlink(missing_ok=True)
    return path


# The checks of every build (the user's rule, 2026-10-25), and the readable
# outputs they can write. lint.py and cmake/checks.py until 2026-10-25, now
# here: they run in this process, already native.
#
# From <build>/compile_commands.json (a native build's, with its PCH), over
# the project's own files (src/; vendored and generated code stay out):
# clangd --check on every source and header (clangd infers a header's flags
# from a source; .clang-tidy's findings included), clang-tidy and
# clang-check --analyze on every source. Into <build>/lint/, when asked:
# --ast (clang-check -ast-dump as text: with the build's PCH it holds the
# file's own declarations, not the headers the PCH parsed, so it stays
# readable), --ir (-S -emit-llvm) and --asm (-S -fno-lto: with ThinLTO on, -S
# alone gives IR). Each result is kept in <build>/lint/state.json under a key
# of the command and the dates of the file, the project headers it includes
# (followed through theirs), .clang-tidy, .clangd and the database: what
# didn't change isn't run again, and the result is the same, only sooner.

CHECK_JOBS = 3  # Files at once by default: each clangd takes hundreds of MB.
SOURCES = (".c", ".cc", ".cpp", ".cxx")
HEADERS = (".h", ".hh", ".hpp")
LAUNCHERS = {"ccache", "sccache"}
# Flags that take the next argument and only matter to the object file.
WITH_VALUE = {"-o", "-MT", "-MF", "-MQ"}
ALONE = {"-c", "-MD", "-MMD"}
INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)
# clangd --check: "E[12:34:56.789] [unused-includes] Line 23: …", and
# IncludeCleaner's "Failed to get an entry".
CLANGD_FINDING = re.compile(r"^E\[[^\]]*\] (\[[^\]]+\] Line \d+:.*|.*Failed to "
                            r"get an entry.*)$", re.M)
# clang-tidy and the analyzer: "path:line:col: warning: … [check]".
COMPILER_FINDING = re.compile(r"^(\S+?:\d+:\d+: (?:warning|error): .*)$", re.M)
OUTPUTS = {"ast": ".txt", "ir": ".ll", "asm": ".s"}


@dataclass(frozen=True)
class Job:
    """One check or output for one file."""

    kind: str  # clangd, clang-tidy, clang-check, ast, ir or asm.
    path: str
    command: list[str]
    cwd: str | None  # None: a scratch dir (the analyzer leaves files).
    output: str | None  # The file its stdout goes to (ast, ir, asm).


class Sources:
    """The project's own sources in a build's compile database."""

    def __init__(self, build_dir: Path) -> None:
        # Real paths: a build configured through another way to this folder
        # (Termux's ~/fedora link to the rootfs) names its files by that one.
        self.build_dir = os.path.realpath(build_dir)
        self.source_dir = os.path.realpath(Path.cwd())
        self.src = os.path.join(self.source_dir, "src") + os.sep
        self.database = os.path.join(self.build_dir, "compile_commands.json")
        with open(self.database, encoding="utf-8") as f:
            entries: list[dict[str, str]] = json.load(f)
        self.entries: dict[str, dict[str, str]] = {}
        for entry in entries:
            path = os.path.realpath(os.path.join(entry["directory"],
                                                 entry["file"]))
            if path.startswith(self.src) and path.endswith(SOURCES):
                self.entries[path] = entry
        self.headers = sorted(
            os.path.join(root, name)
            for root, _, names in os.walk(self.src)
            for name in names if name.endswith(HEADERS))
        self.configs = [os.path.join(self.source_dir, name)
                        for name in (".clang-tidy", ".clangd")] + [self.database]
        self._includes: dict[str, list[str]] = {}

    def rel(self, path: str) -> str:
        return os.path.relpath(path, self.source_dir)

    def includes(self, path: str, seen: set[str] | None = None) -> set[str]:
        """The project headers path includes, followed through theirs."""
        seen = set() if seen is None else seen
        if path not in self._includes:
            try:
                text = Path(path).read_text(errors="replace")
            except OSError:
                text = ""
            found: list[str] = []
            for name in INCLUDE.findall(text):
                for base in (os.path.dirname(path), self.src):
                    candidate = os.path.normpath(os.path.join(base, name))
                    if os.path.exists(candidate):
                        found.append(candidate)
                        break
            self._includes[path] = found
        for header in self._includes[path]:
            if header not in seen:
                seen.add(header)
                self.includes(header, seen)
        return seen

    def key(self, job: Job) -> str:
        """What a result depends on, as one hash."""
        inputs = [job.path, *sorted(self.includes(job.path)), *self.configs]
        digest = hashlib.sha1(json.dumps(job.command).encode())
        for item in inputs:
            try:
                digest.update(f"{item}:{os.path.getmtime(item)}".encode())
            except OSError:
                digest.update(f"{item}:-".encode())
        return digest.hexdigest()

    def jobs(self, check: bool, outputs: list[str]) -> list[Job]:
        """Every check (when `check`) and output asked, file by file."""
        lint_dir = os.path.join(self.build_dir, "lint")
        work: list[Job] = []
        for path in sorted(self.entries):
            entry = self.entries[path]
            directory = entry["directory"]
            if check:
                work += [
                    Job("clangd", path,
                        ["clangd", f"--check={path}", "--check-locations=false",
                         f"--compile-commands-dir={self.build_dir}"],
                        directory, None),
                    Job("clang-tidy", path,
                        ["clang-tidy", "--quiet", "-p", self.build_dir, path],
                        directory, None),
                    # The analyzer's report as text: no .plist files.
                    Job("clang-check", path,
                        ["clang-check", "--analyze", "-p", self.build_dir,
                         "--extra-arg=-Xclang",
                         "--extra-arg=-analyzer-output=text", path],
                        None, None),
                ]
            compile_args = without_output(object_command(entry))
            commands = {
                "ast": ["clang-check", "--ast-dump", "-p", self.build_dir,
                        "--extra-arg=-fno-color-diagnostics", path],
                "ir": [*compile_args, "-S", "-emit-llvm", "-o", "-"],
                "asm": [*compile_args, "-S", "-fno-lto", "-o", "-"],
            }
            for kind in outputs:
                out = os.path.join(lint_dir, kind,
                                   self.rel(path) + OUTPUTS[kind])
                work.append(Job(kind, path, commands[kind], directory, out))
        if check:
            work += [Job("clangd", path,
                         ["clangd", f"--check={path}", "--check-locations=false",
                          f"--compile-commands-dir={self.build_dir}"],
                         self.source_dir, None)
                     for path in self.headers]
        return work

    def findings(self, kind: str, code: int, printed: str) -> list[str]:
        """What a job found, as lines; [] when it found nothing."""
        if kind == "clangd":
            found = [m.group(1) for m in CLANGD_FINDING.finditer(printed)]
        elif kind in ("clang-tidy", "clang-check"):
            # Only the project's own files: Qt's headers are not ours to fix.
            found = [line for line in COMPILER_FINDING.findall(printed)
                     if os.path.abspath(line.split(":", 1)[0]).startswith(
                         self.src) or not line.startswith("/")]
        else:  # ast, ir, asm: an output, made or not.
            return [] if code == 0 else [f"{kind} failed:\n{printed.strip()}"]
        if code != 0 and not found:
            found = [f"{kind} exited with {code}"]
        return found


def object_command(entry: dict[str, str]) -> list[str]:
    """The entry's command as a list, without a launcher (ccache)."""
    args = (entry["arguments"] if "arguments" in entry
            else shlex.split(entry["command"]))
    if os.path.basename(args[0]) in LAUNCHERS:
        args = args[1:]
    return list(args)


def without_output(args: list[str]) -> list[str]:
    """The command less -c, -o <object> and the dependency file flags."""
    kept: list[str] = []
    skip = False
    for arg in args:
        if skip:
            skip = False
        elif arg in WITH_VALUE:
            skip = True
        elif arg not in ALONE:
            kept.append(arg)
    return kept


def run_job(job: Job, scratch: str) -> tuple[int, str]:
    """Runs a job; returns its exit code and what it printed (its stderr
    alone when its stdout went to the output file)."""
    if job.output is None:
        done = subprocess.run(job.command, cwd=job.cwd or scratch,
                              capture_output=True, text=True,
                              errors="replace", check=False)
        return done.returncode, done.stdout + done.stderr
    os.makedirs(os.path.dirname(job.output), exist_ok=True)
    part = job.output + ".part"
    with open(part, "w", encoding="utf-8") as out:
        done = subprocess.run(job.command, cwd=job.cwd or scratch, stdout=out,
                              stderr=subprocess.PIPE, text=True,
                              errors="replace", check=False)
    if done.returncode == 0:
        os.replace(part, job.output)
    else:
        os.remove(part)
    return done.returncode, done.stderr


def cpp_checks(build_dir: Path, check: bool, outputs: list[str], jobs: int,
               only: list[str], only_checks: bool) -> int:
    """The C++ checks and outputs; returns how many findings there were.
    `only` (parts of a path) narrows the outputs, and the checks too when
    `only_checks` (--check-only: nothing is installed after it)."""
    sources = Sources(build_dir)
    if not sources.entries:
        raise Failure(f"no source of {sources.src} in {sources.database}")
    state_path = Path(sources.build_dir, "lint", "state.json")
    try:
        state: dict[str, dict[str, object]] = json.loads(state_path.read_text())
    except (OSError, ValueError):
        state = {}

    def wanted(job: Job) -> bool:
        narrowed = job.output is not None or only_checks
        return not (only and narrowed) or any(text in job.path for text in only)

    work = [job for job in sources.jobs(check, outputs) if wanted(job)]
    results: dict[str, list[str]] = {}
    todo: list[tuple[str, Job, str]] = []
    for job in work:
        name = f"{job.kind}:{sources.rel(job.path)}"
        key = sources.key(job)
        kept = state.get(name)
        if (kept and kept.get("key") == key and
                (job.output is None or os.path.exists(job.output))):
            found = kept.get("found")
            results[name] = [str(line) for line in found] if isinstance(
                found, list) else []
        else:
            todo.append((name, job, key))
    print(f"checks: {len(todo)} to do, {len(work) - len(todo)} unchanged",
          flush=True)

    lock = threading.Lock()

    def one(item: tuple[str, Job, str]) -> tuple[str, list[str]]:
        name, job, key = item
        with tempfile.TemporaryDirectory() as scratch:
            code, printed = run_job(job, scratch)
        found = sources.findings(job.kind, code, printed)
        with lock:
            state[name] = {"key": key, "found": found}
        return name, found

    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for n, (name, found) in enumerate(pool.map(one, todo), 1):
            results[name] = found
            mark = "ok" if not found else f"{len(found)} found"
            print(f"[{n}/{len(todo)}] {name}: {mark}", flush=True)

    state_path.parent.mkdir(parents=True, exist_ok=True)
    part = state_path.with_name(state_path.name + ".part")
    part.write_text(json.dumps(state, indent=1, sort_keys=True))
    part.replace(state_path)

    total: dict[str, int] = {}
    for name in sorted(results):
        if found := results[name]:
            kind = name.split(":", 1)[0]
            total[kind] = total.get(kind, 0) + len(found)
            print(f"\n{name}:")
            for line in found:
                print(f"  {line}")
    summary = ", ".join(f"{kind} {count}" for kind, count in sorted(total.items()))
    print(f"\nchecks: {summary or 'nothing found'}")
    for kind in outputs:
        print(f"  {kind}: {Path(sources.build_dir, 'lint', kind, 'src')}")
    return sum(total.values())


def python_wanted(args: argparse.Namespace) -> bool:
    """pyright runs unless --check-only --only names no .py file."""
    return not (args.check_only and args.only and
                not any(".py" in text for text in args.only))


def pyright_check(args: argparse.Namespace) -> None:
    """pyright in strict mode (pyrightconfig.json: typeCheckingMode strict,
    2026-10-25, the user's request) on the project's Python, buildApk.py and
    cmake/*.py; a finding stops the run before the worker starts. The
    front's step, since pyright is the container's (Termux has none): a run
    started natively notes that and goes on."""
    if (args.no_check or args.unfreeze or not python_wanted(args) or
            not Path("pyrightconfig.json").exists()):
        return
    if shutil.which("pyright") is None:
        print("\n(pyright: none on this side, Termux's; a run started in the "
              "container checks the Python)")
        return
    with step("pyright (strict)"):
        if stream(["pyright"])[0] != 0:
            raise Failure("pyright found something (above): fix it, or "
                          "--no-check to go on without the checks")


def qml_wanted(args: argparse.Namespace) -> bool:
    """qmllint runs unless --check-only --only names no .qml file."""
    return not (args.check_only and args.only and
                not any(".qml" in text for text in args.only))


def lint(args: argparse.Namespace, target: Target) -> None:
    """The checks on the build just made: qmllint (any warning fails, an
    untyped binding too, but its "can be shadowed" notes), then the C++
    ones; a finding stops the run before anything is installed. --ast,
    --ir, --asm and --doc go along."""
    check = not args.no_check
    outputs = [kind for kind in OUTPUTS if getattr(args, kind)]
    if not check and not outputs and not args.doc:
        return
    if not (target.build_dir / "compile_commands.json").exists():
        raise Failure(f"no {target.build_dir}/compile_commands.json: build "
                      "it first (without --check-only)")
    failed: list[str] = []
    # A project with QML has its lint settings at the root (.qmllint.ini).
    if check and Path(".qmllint.ini").exists() and qml_wanted(args):
        with step("qmllint"):
            # The target fails on any warning (.qmllint.ini's MaxWarnings=0);
            # -k 0 lints every module, and qmllint_check.py decides.
            capture(["cmake", "--build", str(target.build_dir), "--target",
                     "all_qmllint_json", "--", "-k", "0"], timeout=1800)
            if stream([sys.executable, "cmake/qmllint_check.py",
                       str(target.build_dir), "."])[0] != 0:
                failed.append("qmllint")
    if check or outputs:
        with step("C++ checks" if check else "C++ outputs"):
            if cpp_checks(target.build_dir, check, outputs,
                          args.jobs or CHECK_JOBS, args.only, args.check_only):
                failed.append("the C++ checks")
    if args.doc:
        with step("doc (Doxygen)"):
            out = (target.build_dir / "doc").resolve()
            out.mkdir(parents=True, exist_ok=True)
            if stream(["env", f"DOC_OUT={out}", "doxygen", "Doxyfile"])[0]:
                failed.append("Doxygen")
            print(f"    {out}/html/index.html")
    if failed:
        raise Failure(f"{' and '.join(failed)} found something (above): fix "
                      "it, or --no-check to go on without the checks")


def open_on_x11(preview: bool = False) -> None:
    """run-termux.sh: the Termux build on Termux:X11; qml-preview.sh: the
    preview build, under qmlpreview."""
    script = "qml-preview.sh" if preview else "run-termux.sh"
    with step("open on Termux:X11"):
        if stream(native("sh", script))[0] != 0:
            raise Failure(f"{script} failed (see the output above)")


def follow_file(path: Path) -> None:
    """A log file as it grows, until Ctrl+C."""
    print(f"\n==> {path}; Ctrl+C to stop", flush=True)
    try:
        stream(["tail", "-n", "+1", "-F", str(path)])
    except KeyboardInterrupt:
        print()


def sign(target: Target) -> None:
    """Signs the APK with the release key."""
    with step("sign"):
        # No fallback to the debug key: its APK can't go over the installed,
        # release-signed app.
        if not (Path(KEYSTORE).exists() and Path(KEYSTORE_PASS).exists()):
            raise Failure(f"no release key: {KEYSTORE} and {KEYSTORE_PASS} "
                          "(see CLAUDE.md, \"Release key\")")
        # PKCS12: the key's password is the store's.
        code, _ = stream(termux(
            "apksigner", "sign", "--ks", KEYSTORE, "--ks-key-alias", KEY_ALIAS,
            "--ks-pass", f"file:{KEYSTORE_PASS}", "--out",
            str(target.signed_apk), str(target.unsigned_apk)))
        if code != 0:
            raise Failure("apksigner failed")
    size_mb = target.signed_apk.stat().st_size / 1e6
    print(f"APK: {target.signed_apk} ({size_mb:.1f} MB)")


def connect(port: str | None = None) -> str | None:
    """`native --adb [port]`: Termux's adb connected; its serial, or None."""
    # `native --adb` is native-run's own (also natively), not a command.
    code, out = capture(["native", "--adb", *([port] if port else [])],
                        timeout=60)
    lines = out.strip().splitlines()
    return lines[-1].strip() if code == 0 and lines else None


def mdns_ports() -> list[str]:
    """Wireless debugging ports announced over mDNS (_adb-tls-connect._tcp).

    Asked of a Fedora adb server of its own on MDNS_ADB_PORT, since the one
    on 5037 may be Termux's, which has no mDNS. Empty when nothing answers.
    """
    if shutil.which("adb") is None or running_natively():
        return []  # Natively, adb is Termux's.
    ports: list[str] = []
    try:
        for _ in range(6):  # Discovery takes a moment after the server starts.
            _, out = capture(["adb", "-P", MDNS_ADB_PORT, "mdns", "services"],
                             timeout=15)
            ports = [line.split()[-1].rsplit(":", 1)[-1]
                     for line in out.splitlines()
                     if "_adb-tls-connect._tcp" in line]
            if ports:
                break
            time.sleep(1)
    finally:
        capture(["adb", "-P", MDNS_ADB_PORT, "kill-server"], timeout=15)
    return ports


def adb_serial(port: str | None, prompt: bool = True) -> str | None:
    """The phone's adb serial, connecting Termux's adb when it isn't.

    In order: the port given; an existing connection, or the port found
    through rish (Shizuku), both by `native --adb`; the ports announced over
    mDNS; and, run from a terminal (prompt), the port the user reads in
    Developer options, which this opens on the phone. Wireless debugging is
    never switched on from here: that restarts adbd and drops Shizuku.
    """
    if port:
        serial = connect(port)
        if serial:
            return serial
        print(f"(could not connect on port {port})")
    serial = connect()
    if serial:
        return serial
    for found in mdns_ports():
        print(f"(wireless debugging announced over mDNS on port {found})")
        serial = connect(found)
        if serial:
            return serial
    # Not in the native re-run: there stdin is the tmux pane of `native`'s
    # session, a terminal nobody types in, so the prompt hung there (and
    # opened Developer options on the phone) until the run was killed.
    if prompt and sys.stdin.isatty():
        capture(termux("am", "start", "-a",
                       "android.settings.APPLICATION_DEVELOPMENT_SETTINGS"))
        typed = input("Wireless debugging port (Developer options > Wireless "
                      "debugging, opened on the phone; Enter to skip): ")
        if typed.strip():
            serial = connect(typed.strip())
            if serial:
                return serial
    print("(no adb: wireless debugging is off or unreachable)")
    return None


def adb(serial: str, *args: str) -> list[str]:
    """An adb command for the phone, run with Termux's adb."""
    return termux("adb", "-s", serial, *args)


def check_same_key(lines: list[str]) -> None:
    """Stops when the installed app is signed with another key. Never
    uninstalls it: that loses the playlists, positions and settings."""
    if any(OTHER_KEY in line for line in lines):
        raise Failure(
            f"the installed {PACKAGE} is signed with another key (the debug "
            "key before 2026-10-25?); it updates only once uninstalled, which "
            f"loses its data: adb uninstall {PACKAGE}, then run this again")


def install_with_adb(serial: str, apk: Path) -> None:
    """adb install -r, then the package's version and update time."""
    with step(f"install (adb, {serial})"):
        code, lines = stream(adb(serial, "install", "-r", str(apk)))
        check_same_key(lines)
        if code != 0:
            raise Failure("adb install failed")
    _, out = capture(adb(serial, "shell", "dumpsys", "package", PACKAGE))
    for line in out.splitlines():
        if "lastUpdateTime" in line or "versionName" in line:
            print(line.strip())


def rish_works() -> bool:
    """Whether rish is here and Shizuku answers."""
    return (shutil.which("rish") is not None and
            capture(["rish", "-c", "true"], timeout=20)[0] == 0)


def install_with_rish(apk: Path) -> None:
    """pm install as the shell user, through rish (Shizuku)."""
    with step("install (rish, pm install)"):
        shutil.copyfile(apk, SHARED_APK)
        tmp = f"/data/local/tmp/{SHARED_APK.name}"
        code, lines = stream(["rish", "-c",
                              f"cp {SHARED_APK} {tmp} && rm {SHARED_APK} && "
                              f"pm install -r {tmp}; status=$?; rm -f {tmp}; "
                              "exit $status"])
        check_same_key(lines)  # rish exits 0 whatever happened.
        if code != 0:
            raise Failure("pm install failed")


def open_app(serial: str | None) -> bool:
    """Starts the app; True when it started."""
    if serial:
        args = adb(serial, "shell", "am", "start", "-n", ACTIVITY)
    else:
        args = termux("am", "start", "-n", ACTIVITY)  # Termux's own am.
    code, out = capture(args)
    return code == 0 and "Error" not in out and "does not exist" not in out


def follow_log(serial: str) -> None:
    """The app's logcat, minus the system's chatter, until Ctrl+C."""
    pid = ""
    for _ in range(10):
        _, out = capture(adb(serial, "shell", "pidof", PACKAGE))
        pid = out.strip()
        if pid:
            break
        time.sleep(1)
    if not pid:
        raise Failure("the app is not running, so there is no log to follow")
    noise = ("Oplus", "BufferQueue", "BufferPool", "VRI[", "ViewRootImpl",
             "HWUI", "ResourcesManager")
    print(f"\n==> log of {PACKAGE} (pid {pid}); Ctrl+C to stop", flush=True)
    try:
        stream(adb(serial, "logcat", f"--pid={pid}", "*:I"),
               show=lambda line: not any(tag in line for tag in noise))
    except KeyboardInterrupt:
        print()


def notify_no_access(what: str) -> None:
    """A notification on the phone (Termux:API) when neither adb nor Shizuku
    answers: the user asked to be told (2026-10-17). A tap opens Developer
    options; the id is adb-wifi's, so one replaces the other."""
    capture(termux(
        "termux-notification", "--id", "adb-wifi", "--priority", "high",
        "--title", "buildApk: sem Shizuku nem depuração sem fio",
        "--content", f"{what} Ligue o Shizuku ou a depuração sem fio. "
        "Toque para abrir as Opções do desenvolvedor.",
        "--action",
        "am start -a android.settings.APPLICATION_DEVELOPMENT_SETTINGS"),
        timeout=30)


def phone_shell() -> Callable[[str], str] | None:
    """A way to run shell commands on the phone as the shell user: adb when
    connected, else rish; None with neither."""
    serial = connect()
    if serial:
        return lambda command: capture(adb(serial, "shell", command),
                                       timeout=120)[1]
    if rish_works():
        return lambda command: capture(["rish", "-c", command],
                                       timeout=120)[1]
    return None


def kept_packages(shell: Callable[[str], str]) -> set[str]:
    """What is never frozen besides KEEP_PREFIXES: the home screen, the
    keyboard, and the apps playing sound (a media session PLAYING, or audio
    focus held), so the user's music goes on."""
    kept: set[str] = set()
    home = shell("cmd package resolve-activity --brief "
                 "-a android.intent.action.MAIN "
                 "-c android.intent.category.HOME").strip().splitlines()
    if home and "/" in home[-1]:
        kept.add(home[-1].split("/")[0])
    keyboard = shell("settings get secure default_input_method").strip()
    if "/" in keyboard:
        kept.add(keyboard.split("/")[0])
    package = None
    for line in shell("dumpsys media_session").splitlines():
        if "package=" in line:
            package = line.split("package=", 1)[1].split()[0]
        elif "state=PLAYING" in line and package:
            kept.add(package)
    for line in shell("dumpsys audio").splitlines():
        if "-- pack: " in line and "loss: none" in line:
            kept.add(line.split("-- pack: ", 1)[1].split()[0])
    return kept


def unboost(shell: Callable[[str], str], state: dict) -> None:
    """Undoes a boost: unsuspends what it froze, puts the power settings
    back."""
    for package in state.get("frozen", []):
        shell(f"pm unsuspend {package}")
    if state.get("low_power") == "1":
        shell("cmd power set-mode 1")
    perf = state.get("high_performance_mode_on")
    if perf in ("0", "1"):
        shell(f"settings put system high_performance_mode_on {perf}")
    BOOST_STATE.unlink(missing_ok=True)


def restore_leftover_boost(shell: Callable[[str], str] | None) -> None:
    """A boost a dead run left behind, undone."""
    if not BOOST_STATE.exists() or shell is None:
        return
    state = json.loads(BOOST_STATE.read_text(encoding="utf-8"))
    print(f"(undoing the boost of an earlier run: "
          f"{len(state.get('frozen', []))} apps unfrozen)")
    unboost(shell, state)


def cpu_max_mhz() -> str:
    """The big cores' current frequency cap, to see the power mode work."""
    try:
        khz = Path("/sys/devices/system/cpu/cpu7/cpufreq/scaling_max_freq")
        return f"{int(khz.read_text()) // 1000} MHz"
    except (OSError, ValueError):
        return "?"


@contextmanager
def boost(enabled: bool) -> Generator[None, None, None]:
    """While the build runs: battery saver off and ColorOS's high
    performance mode on, the other apps force-stopped and suspended (pm
    suspend: they can't start again meanwhile), cached processes killed.
    Everything goes back afterwards, even when the build fails. The shell
    user can't raise Termux's priority itself (no renice up across uids, no
    cpuset writes); Termux already runs in top-app or foreground with all
    eight cores, so the gain is power and memory. Neither lifts thermal
    throttling: at a skin temperature of 42 °C (thermal status 2) ColorOS
    capped the big cores at 1804 of 2112 MHz and the little ones at 1612 of
    2016, whatever the power mode; doing less work (precompiled headers, QML
    as bytecode, ccache) is what helps there."""
    shell = phone_shell() if enabled else None
    restore_leftover_boost(shell)
    if shell is None:
        if enabled:
            print("\n(no adb or Shizuku: building without the boost)")
            notify_no_access("Compilando sem congelar os outros apps.")
        yield
        return
    with step("boost"):
        before_mb, before_cap = available_mb(), cpu_max_mhz()
        state = {
            "low_power": shell("settings get global low_power").strip(),
            # ColorOS keeps it in the system table, not global.
            "high_performance_mode_on":
                shell("settings get system high_performance_mode_on").strip(),
            "frozen": [],
        }
        third_party = {line.split(":", 1)[1].strip() for line in
                       shell("pm list packages -3").splitlines()
                       if line.startswith("package:")}
        running = {line.strip().split(":")[0] for line in
                   shell("ps -A -o NAME").splitlines()[1:]}
        kept = kept_packages(shell)
        state["frozen"] = sorted(
            package for package in
            (running & (third_party | set(HEAVY_SYSTEM_APPS))) |
            (third_party & set(ALWAYS_FREEZE))
            if package not in kept and not package.startswith(KEEP_PREFIXES))
        # Written first: if this run dies, the next one undoes it.
        BOOST_STATE.write_text(json.dumps(state), encoding="utf-8")
        shell("cmd power set-mode 0; "
              "settings put system high_performance_mode_on 1")
        if state["frozen"]:
            shell("; ".join(f"am force-stop {package}; "
                            f"pm suspend {package} >/dev/null"
                            for package in state["frozen"]))
        shell("am kill-all")
        time.sleep(2)
        print(f"froze {len(state['frozen'])} apps "
              f"({', '.join(state['frozen']) or 'none'}); kept "
              f"{', '.join(sorted(kept)) or 'nothing extra'}")
        print(f"free memory {before_mb} -> {available_mb()} MB; big cores' "
              f"cap {before_cap} -> {cpu_max_mhz()}")
    try:
        yield
    finally:
        with step("unboost"):
            unboost(shell, state)


def git_out(*args: str) -> str:
    """A git command's output in the project, stripped ("" on failure)."""
    code, out = capture(["git", *args], timeout=120)
    return out.strip() if code == 0 else ""


def cloud_build() -> None:
    """The APK of the commit on GitHub's main, built by GitHub Actions
    (WORKFLOW): its run for that commit (the push started one), else one
    started now; watched to its end, its unsigned APK downloaded into
    build-cloud/. Runs in the container, where gh is; the phone signs it."""
    if shutil.which("gh") is None:
        raise Failure("--cloud needs gh (GitHub's CLI), logged in")
    with step("cloud: the commit"):
        capture(["git", "fetch", "-q", "origin"], timeout=120)
        remote = git_out("rev-parse", "origin/main")
        local = git_out("rev-parse", "HEAD")
        if not remote:
            raise Failure("no origin/main: is the remote there?")
        if local != remote:
            print(f"(GitHub's main is {remote[:7]}, here HEAD is {local[:7]}: "
                  "the cloud builds GitHub's; push to build yours)")
        if git_out("status", "--porcelain", "--untracked-files=no"):
            print("(uncommitted changes here are not in the cloud build)")
        print(f"main = {remote[:7]} "
              f"{git_out('log', '-1', '--format=%s', remote)}")

    def runs() -> list[dict]:
        _, out = capture(["gh", "run", "list", "--workflow", WORKFLOW,
                          "--commit", remote, "--limit", "5", "--json",
                          "databaseId,status,conclusion"], timeout=60)
        try:
            return json.loads(out or "[]")
        except ValueError:
            return []

    with step("cloud: the run"):
        found = [run for run in runs()
                 if run.get("conclusion") in ("", None, "success")]
        if not found:
            # None yet (the push's paths had no app file), or only failed or
            # cancelled ones: a new one.
            code, out = capture(["gh", "workflow", "run", WORKFLOW,
                                 "--ref", "main"], timeout=60)
            if code != 0:
                raise Failure(f"gh workflow run failed: {out.strip()}")
            for _ in range(30):  # It takes a few seconds to be listed.
                time.sleep(3)
                found = [run for run in runs()
                         if run.get("conclusion") in ("", None)]
                if found:
                    break
            if not found:
                raise Failure("the new run didn't show up; see "
                              f"`gh run list --workflow {WORKFLOW}`")
        run_id = str(found[0]["databaseId"])
        print(f"run {run_id} ({found[0].get('status')})")
    with step("cloud: the build"):
        watched = watch_run(run_id)
        cloud_log(run_id, failed=watched != 0)
        if watched != 0:
            raise Failure(f"the cloud build failed (above; the whole log in "
                          f"{LOGS}/cloud-{run_id}.log)")
    with step("cloud: download"):
        folder = CLOUD.unsigned_apk.parent
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        if capture(["gh", "run", "download", run_id, "--name", ARTIFACT,
                    "--dir", str(folder)], timeout=600)[0] != 0:
            raise Failure(f"couldn't download {ARTIFACT} of run {run_id}")
        if not CLOUD.unsigned_apk.exists():
            raise Failure(f"no {CLOUD.unsigned_apk.name} in the artifact")
        size_mb = CLOUD.unsigned_apk.stat().st_size / 1e6
        print(f"{CLOUD.unsigned_apk} ({size_mb:.1f} MB, unsigned)")


# gh run watch, piped, prints the whole table again at every refresh; a
# step's line is "  <mark> <name>": ✓ done, X failed, * running or waiting.
WATCH_STEP = re.compile(r"^ {2}(\S) (.+)$")
WATCH_SKIP = ("Refreshing run status", "Triggered via")


def watch_run(run_id: str, interval: int = 15) -> int:
    """Follows the run to its end, printing only what changed: each step as
    it ends, with the time and how long it took, so the terminal and the
    run's log get a timeline, not the table over and over. Returns gh's
    exit code (not 0 when the run failed)."""
    marks: dict[str, str] = {}
    seen: set[str] = set()
    started = {"at": time.monotonic()}

    def show(line: str) -> bool:
        text = line.rstrip("\n")
        if match := WATCH_STEP.match(text):
            mark, name = match.groups()
            if marks.get(name) == mark:
                return False
            marks[name] = mark
            if mark == "*":  # Running or waiting: the end is what counts.
                return False
            now = time.monotonic()
            took = now - started["at"]
            started["at"] = now
            print(f"{time.strftime('%H:%M:%S')} {mark} {name} ({took:.0f} s)",
                  flush=True)
            return False
        if not text.strip() or text.startswith(WATCH_SKIP) or text in seen:
            return False
        seen.add(text)
        return True

    print(f"(every {interval} s, each step as it ends)", flush=True)
    return stream(["gh", "run", "watch", run_id, "--exit-status",
                   "--interval", str(interval)], show=show)[0]


def cloud_log(run_id: str, failed: bool, tail: int = 60) -> None:
    """The run's whole log, as GitHub's site shows it (each line as
    "job<TAB>step<TAB>time text"), into logs/cloud-<run>.log; on a failure
    the end of the failed steps' too. GitHub hands logs out only once a job
    is over: while it runs, the site streams them, the API doesn't."""
    LOGS.mkdir(exist_ok=True)
    path = LOGS / f"cloud-{run_id}.log"
    code, out = capture(["gh", "run", "view", run_id, "--log"], timeout=300)
    if code == 0:
        path.write_text(out)
        print(f"the cloud's log: {path} ({len(out.splitlines())} lines)")
    else:
        print(f"no log for run {run_id} yet: {out.strip()[:200]}")
    if failed:
        _, out = capture(["gh", "run", "view", run_id, "--log-failed"],
                         timeout=300)
        print(f"\n==> the failed steps (their last {tail} lines)")
        for line in out.splitlines()[-tail:]:
            print(f"  {line}")


def install_and_open(args: argparse.Namespace, target: Target) -> None:
    """The APK's steps after the build: sign, install, open, log."""
    sign(target)
    if not args.no_install:
        serial = adb_serial(args.port, prompt=not args.native_rerun)
        if serial:
            install_with_adb(serial, target.signed_apk)
        elif rish_works():
            install_with_rish(target.signed_apk)
        else:
            # Not Android's installer: it calls Play Protect.
            notify_no_access("O APK está pronto, mas não dá para instalar.")
            raise Failure(
                "no adb and no Shizuku to install with. Start Shizuku "
                "(then `native --adb` finds the wireless debugging port "
                "by itself) and run again: what is built stays built")
        if not args.no_run:
            with step("open"):
                if not open_app(serial):
                    raise Failure("could not open the app")
        # The front follows it, once the worker is over (see launch).
        if args.log and not args.native_rerun:
            if serial is None:
                raise Failure("--log needs adb")
            follow_log(serial)


USAGE = """\
examples:
  ./buildApk.py                     build, check, sign, install, open the APK
  ./buildApk.py -x                  the same with ThinLTO and -O3 (build-max/)
  ./buildApk.py -bxl                -x, no boost (-b), then follow the log (-l)
  ./buildApk.py -xv                 -x with Gradle at info and the Maven tree
  ./buildApk.py -xn                 build and sign only, no install
  ./buildApk.py -xj2                two jobs at once, compile and checks
  ./buildApk.py -N                  without the checks
  ./buildApk.py -xad                also the ASTs as text and the API docs
  ./buildApk.py -xk                 only the checks, on build-max/ as it is
  ./buildApk.py -xka -o ytdlp       only src/ytdlp.cpp: its checks and AST
  ./buildApk.py -tl                 for Termux:X11, then follow its log
  ./buildApk.py -p                  live QML preview on Termux:X11
  ./buildApk.py -g                  GitHub Actions builds; the phone signs
  ./buildApk.py -u                  undo a boost a dead run left behind
  ./buildApk.py -T                  follow the newest run's log (Ctrl+C)
  ./buildApk.py -xB                 start it in the background, give the
                                    terminal back (-T follows it later)

letters (combine the ones without a value; one with a value goes last, as
-xj2, or alone, as -o ytdlp):
  -t termux   -x max-optimization  -c clean      -n no-install  -r no-run
  -l log      -b no-boost          -u unfreeze   -f force       -p preview
  -g cloud    -P PORT              -N no-check   -a ast         -i ir
  -s asm      -d doc               -j JOBS       -o TEXT        -k check-only
  -v verbose  -e usage             -T tail       -B background
  -L FILE     -h help

the run itself goes on in the background, writing its log, which this
terminal follows (tail -F): Ctrl+C stops the following, not the run.
logs: every run, whole, in logs/buildApk-<preset>-<date>.log (the newest 20);
-v adds logs/maven-<preset>.txt, the Maven libraries as Gradle resolved them.
"""


def make_parser() -> argparse.ArgumentParser:
    """The command line: every option has a letter, and they combine."""
    parser = argparse.ArgumentParser(
        description="Build the APK from the sources, check it and update it "
        "on the phone, or with --termux build the app for Termux:X11.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""\
steps: boost, clean, vcpkg, configure, java, build, maven, lint, sign,
install, open
  java (the APK only): the JDK, Gradle, the Maven repositories and
  libraries of android/build.gradle, and Gradle's settings as they apply.
  maven (-v only): the libraries Gradle resolved, into logs/.
  lint: qmllint (untyped QML fails too), clangd --check, clang-tidy and
  clang-check --analyze on every file (only what changed runs again). A
  finding stops the run before anything is installed; -N skips it. -a, -i,
  -s and -d also write each source's AST as text, LLVM IR and assembly in
  <build>/lint/, and the C++ API by Doxygen in <build>/doc/html/.

./buildApk.py --usage shows examples and every letter.""")
    flag = parser.add_argument
    flag("-t", "--termux", action="store_true",
         help="build for Termux:X11 (preset termux, in build-termux/) and "
         "open it there, instead of the APK")
    flag("-x", "--max-optimization", action="store_true",
         help="build with ThinLTO and -O3 (presets android-max and "
         "termux-max, in build-max/ and build-termux-max/)")
    flag("-c", "--clean", action="store_true",
         help="delete the build dir first, for a full rebuild")
    flag("-n", "--no-install", action="store_true",
         help="stop after signing the APK")
    flag("-r", "--no-run", action="store_true",
         help="don't open the app after installing (or, with --termux, "
         "after building)")
    flag("-l", "--log", action="store_true",
         help="follow the app's log after opening it")
    flag("-b", "--no-boost", action="store_true",
         help="don't freeze the other apps or switch the phone to high "
         "performance while building")
    flag("-u", "--unfreeze", action="store_true",
         help="only undo a boost a dead run left behind")
    flag("-f", "--force", action="store_true",
         help="build even when the phone is hot")
    flag("-p", "--preview", action="store_true",
         help="build for Termux:X11 with live QML preview (preset "
         "termux-preview) and open it under qmlpreview: a saved .qml reloads "
         "in the running app")
    flag("-g", "--cloud", action="store_true",
         help="let GitHub Actions build the APK of GitHub's main "
         "(.github/workflows/build-apk.yml), then sign it here with the "
         "release key and install it: no build on the phone")
    flag("-P", "--port",
         help="wireless debugging port, when Shizuku is down and mDNS finds "
         "nothing")
    flag("-N", "--no-check", action="store_true",
         help="skip the checks (qmllint, clangd, clang-tidy, clang-check) "
         "after the build")
    flag("-a", "--ast", action="store_true",
         help="also write each source's AST as text (<build>/lint/ast/)")
    flag("-i", "--ir", action="store_true",
         help="also write each source's LLVM IR (<build>/lint/ir/)")
    flag("-s", "--asm", action="store_true",
         help="also write each source's assembly (<build>/lint/asm/)")
    flag("-d", "--doc", action="store_true",
         help="also write the C++ API by Doxygen (<build>/doc/html/)")
    flag("-j", "--jobs", type=int, metavar="N",
         help="jobs at once, for the compile and the checks (default: the "
         f"compile by free memory, {MIN_JOBS} to {MAX_JOBS}; the checks "
         f"{CHECK_JOBS})")
    flag("-o", "--only", action="append", default=[], metavar="TEXT",
         help="only the files whose path holds TEXT (src/ytdlp.cpp, or "
         "ytdlp; repeatable): their outputs (-a, -i, -s), and with "
         "--check-only their checks too (qmllint then only if TEXT names "
         "a .qml). A build that installs still checks everything")
    flag("-k", "--check-only", action="store_true",
         help="only the checks and outputs, on the build dir as it is: no "
         "build, no signing, no install")
    flag("-v", "--verbose", action="store_true",
         help="Gradle at info (each Maven download shows), every "
         "deprecation and whole stack traces; then the Maven libraries as "
         "resolved, into logs/")
    flag("-e", "--usage", action="store_true",
         help="show examples and every letter, and stop")
    flag("-B", "--background", "--no-tail", action="store_true",
         help="start the run and give the terminal back at once, without "
         "following its log (./buildApk.py -T follows it later)")
    flag("-L", "--log-file", metavar="FILE",
         help="the run's log there, instead of logs/buildApk-<preset>-<date>"
         ".log")
    flag("-T", "--tail", action="store_true",
         help="follow the newest run's log in logs/ as it grows (tail -F), "
         "e.g. a build running elsewhere; Ctrl+C stops")
    # Added by the container's run when it hands itself to `native`: no
    # questions there (see adb_serial).
    flag("--native-rerun", action="store_true", help=argparse.SUPPRESS)
    # The container's run log, which the native re-run goes on writing.
    flag("--run-log", help=argparse.SUPPRESS)
    return parser


def interrupted(_signum: int, _frame: object) -> None:
    """A SIGTERM to the worker: out through the steps' cleanup (unboost)."""
    raise KeyboardInterrupt


def launch(args: argparse.Namespace, target: Target) -> int:
    """The run as the user started it, in the container or in Termux: the
    parts that need this terminal (the adb port prompt) or the container
    (gh, for --cloud), then the worker, in native Termux and a session of
    its own, writing only to the run's log, which this terminal follows
    (tail -F) until the worker ends. Ctrl+C stops the following, not the
    run; --background doesn't follow at all."""
    if not running_natively() and shutil.which("native") is None:
        print("buildApk: `native` is not on PATH (see ~/native-run)",
              file=sys.stderr)
        return 1
    run_log = log_this_run(target, Path(args.log_file) if args.log_file
                           else None)
    print(f"log: {run_log}")
    serial = None
    try:
        pyright_check(args)
        if args.cloud and not running_natively():
            cloud_build()
        if not (args.termux or args.no_install or args.unfreeze or
                args.check_only):
            serial = adb_serial(args.port)
    except Failure as failure:
        print(f"\nbuildApk: {failure}", file=sys.stderr)
        return 1
    stop_logging()
    offset = run_log.stat().st_size
    python = sys.executable if running_natively() else "python3"
    # The whole run in native Termux: no proot under Python, no `native`
    # round trip per command.
    worker = subprocess.Popen(
        native(python, "buildApk.py", *sys.argv[1:], "--native-rerun",
               "--run-log", str(run_log)),
        stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL, start_new_session=True)
    stop_hint = (f"stop it: {'native ' if not running_natively() else ''}"
                 f"kill -TERM -- -$(cat {run_log.with_suffix('.pid')})")
    if args.background:
        print(f"running in the background: ./buildApk.py -T follows it; "
              f"{stop_hint}")
        return 0
    # Not tail --pid: an exited worker stays a zombie until wait() reaps it,
    # and tail would take it for alive while this waited on tail.
    tail = subprocess.Popen(["tail", "-c", f"+{offset + 1}", "-F",
                             str(run_log)])
    try:
        code = worker.wait()
        time.sleep(1.5)  # tail -F looks once a second: its last lines.
    except KeyboardInterrupt:
        tail.terminate()
        print(f"\nbuildApk: the run goes on in the background: "
              f"./buildApk.py -T follows it again; {stop_hint}",
              file=sys.stderr)
        return 130
    tail.terminate()
    tail.wait()
    if code == 0 and args.log and not args.no_run:
        try:
            if args.termux:
                follow_file(PREVIEW_LOG if args.preview else TERMUX_LOG)
            elif serial:
                follow_log(serial)
            else:
                print("buildApk: --log needs adb", file=sys.stderr)
        except Failure as failure:
            print(f"\nbuildApk: {failure}", file=sys.stderr)
            return 1
    return code


def main() -> int:
    """Runs the steps; returns the exit code."""
    parser = make_parser()
    args = parser.parse_args()
    if args.usage:
        print(USAGE, end="")
        return 0
    if args.tail:
        logs = sorted((Path(__file__).resolve().parent / LOGS).glob(
            "buildApk-*.log"), key=lambda path: path.stat().st_mtime)
        if not logs:
            parser.error(f"no run log in {LOGS}/ yet")
        follow_file(logs[-1])
        return 0
    args.termux = args.termux or args.preview
    outputs = args.ast or args.ir or args.asm
    # The cloud always builds with maximum optimization (android-ci-max).
    if args.cloud and (args.termux or args.clean or args.check_only):
        parser.error("--cloud builds the APK on GitHub: not with --termux, "
                     "--preview, --clean or --check-only")
    if args.termux and (args.no_install or args.port or args.verbose):
        parser.error("--no-install, --port and --verbose are for the APK, "
                     "not --termux (no Gradle there)")
    if args.cloud and (outputs or args.doc):
        parser.error("--ast, --ir, --asm and --doc need a build here, not "
                     "--cloud (its own qmllint and clang-tidy run there)")
    if args.only and not (args.check_only or outputs):
        parser.error("--only narrows the outputs (--ast, --ir, --asm), and "
                     "with --check-only the checks: alone it would do nothing")
    if args.check_only and args.clean:
        parser.error("--check-only checks the build dir as it is: not --clean")
    if args.check_only and args.no_check and not (outputs or args.doc):
        parser.error("--check-only --no-check without --ast, --ir, --asm or "
                     "--doc has nothing to do")
    if args.jobs is not None and args.jobs < 1:
        parser.error("--jobs takes 1 or more")
    if args.background and args.log:
        parser.error("--background gives the terminal back: nothing would "
                     "follow --log there")
    if args.cloud:
        target = CLOUD
    elif args.preview:
        target = TERMUX_PREVIEW
    elif args.termux:
        target = TERMUX_MAX if args.max_optimization else TERMUX
    else:
        target = APK_MAX if args.max_optimization else APK

    # `native` runs jobs in the current directory, seen through the rootfs.
    os.chdir(Path(__file__).resolve().parent)
    if not args.native_rerun:
        return launch(args, target)
    # The worker: its own process group, so stopping it stops ninja and the
    # compilers too, and a SIGTERM still undoes the boost on the way out.
    os.setpgrp()
    signal.signal(signal.SIGTERM, interrupted)
    # A job started by `native` has the container's PATH, which natively
    # misses Termux's own folders.
    os.environ["PATH"] = os.pathsep.join(
        [f"{TERMUX_HOME}/.local/bin", f"{TERMUX_HOME}/rish", f"{PREFIX}/bin",
         "/system/bin", os.environ.get("PATH", "")])
    os.environ.setdefault("RISH_APPLICATION_ID", "com.termux")
    if (JDK / "bin/java").exists():
        os.environ["JAVA_HOME"] = str(JDK)
        os.environ["PATH"] = f"{JDK}/bin{os.pathsep}{os.environ['PATH']}"
    else:
        print(f"buildApk: no {JDK} (pkg install openjdk-25): Gradle runs "
              "on Termux's default java", file=sys.stderr)

    run_log = log_this_run(target, Path(args.run_log) if args.run_log
                           else None, fresh=not args.run_log)
    pid_file = run_log.with_suffix(".pid")
    pid_file.write_text(f"{os.getpid()}\n")
    if args.verbose:
        os.environ["GRADLE_OPTS"] = " ".join(
            [os.environ.get("GRADLE_OPTS", ""), *VERBOSE_GRADLE]).strip()

    start = time.monotonic()
    try:
        if args.unfreeze:
            restore_leftover_boost(phone_shell())
            return 0
        if args.cloud:
            # Built and downloaded on the container's side (cloud_build).
            if not target.unsigned_apk.exists():
                raise Failure("no cloud APK: run it from the container, "
                              "where gh is")
            install_and_open(args, target)
            print(f"\nDone in {time.monotonic() - start:.0f} s.")
            return 0
        check_temperature(args.force)
        if args.check_only:
            # Boosted too: the checks compile every file again.
            with boost(not args.no_boost):
                lint(args, target)
            print(f"\nDone in {time.monotonic() - start:.0f} s.")
            return 0
        with boost(not args.no_boost):
            clean(target, args.clean)
            vcpkg_install(target)
            configure(target)
            if uses_gradle(target):
                java_report(target, args.verbose)
            build(target, args.jobs)
            if args.verbose and uses_gradle(target):
                maven_tree(target)
            # Still boosted: the checks compile every file again.
            lint(args, target)
        if args.termux:
            if not args.no_run:
                open_on_x11(args.preview)
                if args.log and not args.native_rerun:
                    follow_file(PREVIEW_LOG if args.preview else TERMUX_LOG)
        else:
            install_and_open(args, target)
    except Failure as failure:
        print(f"\nbuildApk: {failure}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\nbuildApk: interrupted", file=sys.stderr)
        return 130
    finally:
        pid_file.unlink(missing_ok=True)
    print(f"\nDone in {time.monotonic() - start:.0f} s.")
    return 0

if __name__ == "__main__":
    sys.exit(main())

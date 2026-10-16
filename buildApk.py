#!/usr/bin/env python3
"""Builds the APK from the C++ and QML sources and updates it on the phone.

Steps, each timed:
  clean      with --clean, or when build/ was configured with another toolchain
             than the preset's (CMake ignores a new one on an existing cache);
  vcpkg      vcpkg.json's libraries, built by Termux's vcpkg for the preset's
             triplet (arm64-android, with the NDK) into build/vcpkg_installed,
             when the manifest or the preset changed since the last install.
             The preset's toolchain (vcpkg.cmake) runs the same install at
             every CMake run, but only into a log file: here it shows, and
             CMake then finds everything installed;
  configure  cmake --preset android, only when build/ has no CMake cache yet or
             CMakePresets.json changed since (ninja reruns CMake by itself when
             a CMakeLists.txt, vcpkg.json or vcpkg-configuration.json changes);
  build      cmake --build --preset android: C++, QML, androiddeployqt and
             Gradle (target apk). Retried once when ld.lld dies with Android's
             random "Pointer tag ... was truncated" abort;
  sign       apksigner with the debug key;
  install    adb install -r, to the phone over wireless debugging, connecting
             Termux's adb when it isn't (see adb_serial); without adb, pm
             install through rish (Shizuku).
             Never Android's installer, which calls Play Protect: with neither,
             the script stops;
  open       am start.

The heavy steps run in native Termux through `native`, which maps the current
directory into the rootfs and passes arguments as they are. Run it from the
Fedora container, or from native Termux, where `native` just execs.

Usage: ./buildApk.py [--clean] [--no-install] [--no-run] [--log] [--force]
                     [--port PORT]
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from collections.abc import Callable, Generator
from contextlib import contextmanager
from pathlib import Path

PREFIX = "/data/data/com.termux/files/usr"
TERMUX_HOME = "/data/data/com.termux/files/home"
# Termux's tools first: am and termux-battery-status call
# getprop, which breaks when the container's /bin comes first.
TERMUX_PATH = f"PATH={PREFIX}/bin:/system/bin"

PACKAGE = "com.example.qtmediaplayer"
ACTIVITY = f"{PACKAGE}/org.qtproject.qt.android.bindings.QtActivity"
UNSIGNED_APK = Path(
    "build/android-build/build/outputs/apk/release/"
    "android-build-release-unsigned.apk")
SIGNED_APK = Path("build/android-build/MediaPlayerApp-signed.apk")
KEYSTORE = f"{TERMUX_HOME}/.android/debug.keystore"
# In Download so that rish's shell can read it.
SHARED_APK = Path("/storage/emulated/0/Download/_qtmediaplayer.apk")

PRESET = "android"
CACHE = Path("build/CMakeCache.txt")
# Where vcpkg.cmake installs the manifest's libraries (${CMAKE_BINARY_DIR}).
VCPKG_INSTALLED = Path("build/vcpkg_installed")
VCPKG_STAMP = VCPKG_INSTALLED / ".buildApk-installed"
VCPKG_INPUTS = ("vcpkg.json", "vcpkg-configuration.json", "CMakePresets.json")

HOT_CELSIUS = 42.0  # Battery temperature above which no build starts.
MDNS_ADB_PORT = "5038"  # A Fedora adb server of its own, for mDNS only.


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
           show: Callable[[str], bool] = lambda _: True) -> tuple[int, list[str]]:
    """Runs args, printing the lines `show` accepts; returns code and output."""
    lines: list[str] = []
    with subprocess.Popen(args, stdout=subprocess.PIPE,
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


def native(*args: str) -> list[str]:
    """A command for native Termux."""
    return ["native", *args]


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


def preset() -> dict:
    """The configure preset PRESET from CMakePresets.json."""
    presets = json.loads(Path("CMakePresets.json").read_text(encoding="utf-8"))
    for found in presets["configurePresets"]:
        if found["name"] == PRESET:
            return found
    raise Failure(f"CMakePresets.json has no configure preset {PRESET!r}")


def cached(name: str) -> str | None:
    """A variable's value in build/'s CMake cache; None without one."""
    if not CACHE.exists():
        return None
    for line in CACHE.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith(f"{name}:") and "=" in line:
            return line.split("=", 1)[1]
    return None


def clean(asked: bool) -> None:
    """Deletes build/ when asked, or when its toolchain isn't the preset's."""
    toolchain = preset()["cacheVariables"].get("CMAKE_TOOLCHAIN_FILE")
    old = cached("CMAKE_TOOLCHAIN_FILE")
    if not asked:
        if old is None or old == toolchain:
            return
        print(f"\nbuild/ was configured with the toolchain {old}, and the "
              f"preset now has {toolchain}: CMake keeps the old one on an "
              "existing cache, so build/ starts over", flush=True)
    with step("clean"):
        if stream(native("rm", "-rf", "build"))[0] != 0:
            raise Failure("could not remove build/")


def vcpkg_install() -> None:
    """vcpkg.json's libraries for the preset's triplet, when needed."""
    if not Path("vcpkg.json").exists():
        return
    settings = preset()
    variables = settings["cacheVariables"]
    # CMAKE_TOOLCHAIN_FILE is <vcpkg>/scripts/buildsystems/vcpkg.cmake.
    root = Path(variables["CMAKE_TOOLCHAIN_FILE"]).parents[2]
    vcpkg = root / "vcpkg"
    target = variables["VCPKG_TARGET_TRIPLET"]
    host = variables["VCPKG_HOST_TRIPLET"]
    overlay = Path(variables["VCPKG_OVERLAY_TRIPLETS"])
    if not vcpkg.exists():
        raise Failure(f"no vcpkg at {vcpkg} (Termux's, built from source: "
                      "vcpkg_bootstrap in ~/.termux_env.sh)")
    for triplet in (target, host):
        if not any((folder / f"{triplet}.cmake").exists()
                   for folder in (overlay, root / "triplets",
                                  root / "triplets" / "community")):
            raise Failure(f"no vcpkg triplet {triplet}: neither in {overlay} "
                          f"nor among vcpkg's own")
    inputs = [Path(name) for name in VCPKG_INPUTS if Path(name).exists()]
    if (VCPKG_STAMP.exists() and
            all(VCPKG_STAMP.stat().st_mtime >= path.stat().st_mtime
                for path in inputs)):
        print("\n==> vcpkg: installed (vcpkg.json, vcpkg-configuration.json "
              "and the preset unchanged since)")
        return
    environment = [f"{name}={value}" for name, value
                   in settings.get("environment", {}).items()]
    with step(f"vcpkg ({target})"):
        code, _ = stream(termux(
            *environment, str(vcpkg), "install", f"--vcpkg-root={root}",
            f"--triplet={target}",
            f"--host-triplet={host}", f"--overlay-triplets={overlay}",
            "--x-wait-for-lock", f"--x-install-root={VCPKG_INSTALLED}"))
        if code != 0:
            raise Failure("vcpkg install failed (see the output above)")
    VCPKG_STAMP.touch()


def configure() -> None:
    """cmake --preset android, when build/ has no cache or the preset changed."""
    if (CACHE.exists() and
            CACHE.stat().st_mtime >= Path("CMakePresets.json").stat().st_mtime):
        print("\n==> configure: build/ is configured (ninja reruns CMake "
              "when a CMakeLists.txt or the vcpkg manifest changes)")
        return
    with step("configure"):
        if stream(native("cmake", "--preset", PRESET))[0] != 0:
            raise Failure(f"cmake --preset {PRESET} failed")


def build() -> None:
    """C++, QML, androiddeployqt and Gradle, up to the unsigned APK."""
    with step("build (C++, QML, Gradle)"):
        code, lines = stream(native("cmake", "--build", "--preset", "android"))
        if code != 0 and any("Pointer tag" in line for line in lines):
            print("\nld.lld hit Android's random 'Pointer tag' abort; "
                  "building again", flush=True)
            code, _ = stream(native("cmake", "--build", "--preset", "android"))
        if code != 0:
            raise Failure("the build failed (see the output above)")


def sign() -> None:
    """Signs the APK with the debug key."""
    with step("sign"):
        code, _ = stream(termux(
            "apksigner", "sign", "--ks", KEYSTORE, "--ks-pass", "pass:android",
            "--key-pass", "pass:android", "--out", str(SIGNED_APK),
            str(UNSIGNED_APK)))
        if code != 0:
            raise Failure("apksigner failed")
    size_mb = SIGNED_APK.stat().st_size / 1e6
    print(f"APK: {SIGNED_APK} ({size_mb:.1f} MB)")


def connect(port: str | None = None) -> str | None:
    """`native --adb [port]`: Termux's adb connected; its serial, or None."""
    code, out = capture(native("--adb", port) if port else native("--adb"),
                        timeout=60)
    lines = out.strip().splitlines()
    return lines[-1].strip() if code == 0 and lines else None


def mdns_ports() -> list[str]:
    """Wireless debugging ports announced over mDNS (_adb-tls-connect._tcp).

    Asked of a Fedora adb server of its own on MDNS_ADB_PORT, since the one
    on 5037 may be Termux's, which has no mDNS. Empty when nothing answers.
    """
    if shutil.which("adb") is None:
        return []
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


def adb_serial(port: str | None) -> str | None:
    """The phone's adb serial, connecting Termux's adb when it isn't.

    In order: the port given; an existing connection, or the port found
    through rish (Shizuku), both by `native --adb`; the ports announced over
    mDNS; and, run from a terminal, the port the user reads in Developer
    options, which this opens on the phone. Wireless debugging is never
    switched on from here: that restarts adbd and drops Shizuku.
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
    if sys.stdin.isatty():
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


def install_with_adb(serial: str) -> None:
    """adb install -r, then the package's version and update time."""
    with step(f"install (adb, {serial})"):
        if stream(adb(serial, "install", "-r", str(SIGNED_APK)))[0] != 0:
            raise Failure("adb install failed")
    _, out = capture(adb(serial, "shell", "dumpsys", "package", PACKAGE))
    for line in out.splitlines():
        if "lastUpdateTime" in line or "versionName" in line:
            print(line.strip())


def rish_works() -> bool:
    """Whether rish is here and Shizuku answers."""
    return (shutil.which("rish") is not None and
            capture(["rish", "-c", "true"], timeout=20)[0] == 0)


def install_with_rish() -> None:
    """pm install as the shell user, through rish (Shizuku)."""
    with step("install (rish, pm install)"):
        shutil.copyfile(SIGNED_APK, SHARED_APK)
        tmp = f"/data/local/tmp/{SHARED_APK.name}"
        code, _ = stream(["rish", "-c",
                          f"cp {SHARED_APK} {tmp} && rm {SHARED_APK} && "
                          f"pm install -r {tmp}; status=$?; rm -f {tmp}; "
                          "exit $status"])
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


def main() -> int:
    """Runs the steps; returns the exit code."""
    parser = argparse.ArgumentParser(
        description="Build the APK from the sources and update it on the "
        "phone.")
    parser.add_argument("--clean", action="store_true",
                        help="delete build/ first, for a full rebuild")
    parser.add_argument("--no-install", action="store_true",
                        help="stop after signing the APK")
    parser.add_argument("--no-run", action="store_true",
                        help="install without opening the app")
    parser.add_argument("--log", action="store_true",
                        help="follow the app's log after opening it")
    parser.add_argument("--force", action="store_true",
                        help="build even when the phone is hot")
    parser.add_argument("--port",
                        help="wireless debugging port, when Shizuku is down "
                        "and mDNS finds nothing")
    args = parser.parse_args()

    # `native` runs jobs in the current directory, seen through the rootfs.
    os.chdir(Path(__file__).resolve().parent)
    if shutil.which("native") is None:
        print("buildApk: `native` is not on PATH (see ~/native-run)",
              file=sys.stderr)
        return 1

    start = time.monotonic()
    try:
        check_temperature(args.force)
        clean(args.clean)
        vcpkg_install()
        configure()
        build()
        sign()
        if not args.no_install:
            serial = adb_serial(args.port)
            if serial:
                install_with_adb(serial)
            elif rish_works():
                install_with_rish()
            else:
                # Not Android's installer: it calls Play Protect.
                raise Failure(
                    "no adb and no Shizuku to install with. Start Shizuku "
                    "(then `native --adb` finds the wireless debugging port "
                    "by itself) and run again: what is built stays built")
            if not args.no_run:
                with step("open"):
                    if not open_app(serial):
                        raise Failure("could not open the app")
            if args.log:
                if serial is None:
                    raise Failure("--log needs adb")
                follow_log(serial)
    except Failure as failure:
        print(f"\nbuildApk: {failure}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\nbuildApk: interrupted", file=sys.stderr)
        return 130
    print(f"\nDone in {time.monotonic() - start:.0f} s.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

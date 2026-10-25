"""The CMake presets built, and what CMakePresets.json and a build's cache say."""

from __future__ import annotations

import json
from dataclasses import dataclass
from pathlib import Path

from .common import Failure, PREFIX
from .variant import Variant


# run-termux.sh's log, in Termux's $TMPDIR (the container's /tmp too).
TERMUX_LOG = Path(f"{PREFIX}/tmp/qtmediaplayer.log")


PREVIEW_LOG = Path(f"{PREFIX}/tmp/qmlpreview.log")  # qml-preview.sh's.


@dataclass(frozen=True)
class Target:
    """A configure preset of CMakePresets.json and its build directory."""

    preset: str
    build_dir: Path
    parts: str  # What its build step builds, for the step's name.
    # A Debug build: Gradle's assembleDebug makes the debuggable APK.
    debuggable: bool = False

    @property
    def variant(self) -> Variant:
        return Variant(self.debuggable)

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
        """What Gradle made: assembleRelease's unsigned APK, or
        assembleDebug's (already signed by Gradle with the debug key, and
        signed again with it by sign())."""
        outputs = self.build_dir / "android-build/build/outputs/apk"
        if self.debuggable:
            return outputs / "debug/android-build-debug.apk"
        return outputs / "release/android-build-release-unsigned.apk"

    @property
    def signed_apk(self) -> Path:
        return self.build_dir / "android-build" / self.variant.signed_name


APK = Target("android", Path("build"), "C++, QML, Gradle")


TERMUX = Target("termux", Path("build-termux"), "C++, QML")


APK_MAX = Target("android-max", Path("build-max"), "C++, QML, Gradle")


# The debuggable APK (-D): the C++ in Debug, in build-debug/.
APK_DEBUG = Target("android-debug", Path("build-debug"), "C++ (Debug), QML, "
                   "Gradle", debuggable=True)


TERMUX_MAX = Target("termux-max", Path("build-termux-max"), "C++, QML")


TERMUX_PREVIEW = Target("termux-preview", Path("build-termux-preview"),
                        "C++, QML")


# --cloud: the APK GitHub Actions built (.github/workflows/build-apk.yml), its
# artifact downloaded where unsigned_apk looks.
CLOUD = Target("android-ci-max", Path("build-cloud"), "GitHub Actions")


WORKFLOW = "build-apk.yml"


ARTIFACT = "MediaPlayerApp-unsigned"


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

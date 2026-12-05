"""ready-apk/: a copy of every APK this script signs."""

from __future__ import annotations

import shutil
from pathlib import Path

from .targets import Target

# The user's request (2026-12-03: "cria um pasta ready-apk para os apks
# assinados"); gitignored.
READY = Path("ready-apk")

# The commit's version (cmake/appversion.cmake reads it into the APK's
# versionName); a cloud build's is its commit's, which CloudBuild.finish()
# writes beside the downloaded APK.
VERSION_FILE = "VERSION"


class ReadyApk:
    """A signed APK kept in ready-apk/ as <package>-<version>.apk, beside
    the others: the app, …debug and …reldebug, each version once (a build
    of the same version replaces its file)."""

    def __init__(self, target: Target) -> None:
        self.target = target

    def version(self) -> str:
        """The APK's version: the one the cloud build recorded in its build
        dir, else the checkout's VERSION."""
        for file in (self.target.build_dir / VERSION_FILE, Path(VERSION_FILE)):
            if file.exists():
                text = file.read_text(encoding="utf-8").strip()
                if text:
                    return text
        return "unknown"

    @property
    def path(self) -> Path:
        package = self.target.variant.package
        return READY / f"{package}-{self.version()}.apk"

    def keep(self) -> Path:
        """Copies the signed APK there; returns the copy's path."""
        READY.mkdir(exist_ok=True)
        copy = self.path
        shutil.copy2(self.target.signed_apk, copy)
        print(f"ready: {copy}")
        return copy

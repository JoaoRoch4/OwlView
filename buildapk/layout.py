"""The move to build/: every build dir in one folder (2026-12-03)."""

from __future__ import annotations

import os
import re
import shutil
from pathlib import Path

from .targets import BUILD_ROOT

# The everyday presets' build dir (android, pc-android), build/ until
# 2026-12-03.
EVERYDAY = "build-no-op"

# What CMake wrote with the build dir's absolute path, gone after a move so
# that the next run configures it again in its new place (CMake refuses a
# cache made in another folder). The rest stays: vcpkg_installed/,
# unitybuild/ (the unity blocks, so ccache finds the same ones), the ThinLTO
# cache, lint/.
CONFIGURED = ("CMakeCache.txt", "CMakeFiles")

# A path in .qmlls.ini or a root compile_commands.json link that still names
# the old layout: build/... (the everyday build) or build-<name>/...
OLD_PATH = re.compile(r"(?<![\w./-])build(-[\w-]+)?(?=/|\"|'|,|;|:|\s|$)")


class BuildLayout:
    """Moves a checkout's build dirs from the old layout (build/ as the
    preset android's build dir, build-max/, build-debug/... beside it) to
    the new one (build/build-no-op/, build/build-max/...), once, on the
    first run after the change: so neither a build nor its unity blocks
    and caches are lost. Each moved dir is configured again by its next
    build (ccache keeps that cheap)."""

    def __init__(self, root: Path = Path(".")) -> None:
        self.root = root
        self.build = root / BUILD_ROOT

    def old_everyday(self) -> bool:
        """build/ itself is a build dir (the old layout)."""
        return any((self.build / name).exists()
                   for name in ("CMakeCache.txt", "build.ninja"))

    def old_dirs(self) -> list[Path]:
        """The build-* folders still beside build/."""
        return sorted(path for path in self.root.glob("build-*")
                      if path.is_dir() and not path.is_symlink())

    def needed(self) -> bool:
        return self.old_everyday() or bool(self.old_dirs())

    def migrate(self) -> list[str]:
        """Moves what is in the old layout; returns what moved (old ->
        new), empty when there was nothing to move."""
        if not self.needed():
            return []
        moved: list[str] = []
        if self.old_everyday():
            # build/ -> build/build-no-op/, through a temporary name, since
            # the new folder is inside the old one.
            parked = self.root / f".{BUILD_ROOT.name}-moving"
            self.build.rename(parked)
            self.build.mkdir()
            target = self.build / EVERYDAY
            parked.rename(target)
            self.unconfigure(target)
            moved.append(f"{BUILD_ROOT}/ -> {target}/")
        self.build.mkdir(exist_ok=True)
        for old in self.old_dirs():
            target = self.build / old.name
            if target.exists():
                print(f"build layout: {old}/ stays, {target}/ is already "
                      "there (delete one of them)")
                continue
            old.rename(target)
            self.unconfigure(target)
            moved.append(f"{old}/ -> {target}/")
        self.repoint()
        return moved

    @staticmethod
    def unconfigure(folder: Path) -> None:
        """CMake's cache and files of a moved build dir, made in its old
        place."""
        for name in CONFIGURED:
            path = folder / name
            if path.is_dir():
                shutil.rmtree(path, ignore_errors=True)
            elif path.exists():
                path.unlink()

    @staticmethod
    def new_path(found: re.Match[str]) -> str:
        """An old layout's build dir as the new layout names it."""
        name = found.group(1)
        if name is None:
            return f"{BUILD_ROOT}/{EVERYDAY}"
        return f"{BUILD_ROOT}/build{name}"

    def repoint(self) -> None:
        """The machine's own files that name a build dir: .qmlls.ini
        (gitignored, qmlls's buildDir) and a compile_commands.json link in
        the root."""
        qmlls = self.root / ".qmlls.ini"
        if qmlls.is_file():
            text = qmlls.read_text(encoding="utf-8")
            if EVERYDAY not in text:
                qmlls.write_text(OLD_PATH.sub(self.new_path, text),
                                 encoding="utf-8")
        link = self.root / "compile_commands.json"
        if link.is_symlink():
            old = os.readlink(link)
            if EVERYDAY not in old and f"{BUILD_ROOT}/build-" not in old:
                link.unlink()
                link.symlink_to(OLD_PATH.sub(self.new_path, old))

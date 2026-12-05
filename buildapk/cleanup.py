"""The build's leftovers, removed once a run here ends well."""

from __future__ import annotations

import os
import re
import shutil
from collections.abc import Iterable
from pathlib import Path

# vcpkg's folders of each port on its way into a vcpkg_installed: a port's
# sources and objects (buildtrees/<port>/), its files before they are
# installed (packages/<port>_<triplet>/).
VCPKG_LEFTOVERS = ("buildtrees", "packages")

# A Gradle daemon's log: ~/.gradle/daemon/<version>/daemon-<pid>.out.log.
DAEMON_LOG = re.compile(r"daemon-(\d+)\.out\.log")


def size_of(path: Path) -> int:
    """Bytes under path, links counted as themselves and never followed."""
    if path.is_symlink() or not path.is_dir():
        return path.lstat().st_size
    total = 0
    for folder, _, files in os.walk(path):
        for name in files:
            try:
                total += (Path(folder) / name).lstat().st_size
            except OSError:
                continue
    return total


def remove(path: Path) -> None:
    """A file, a link (not what it names) or a whole folder."""
    if path.is_symlink() or not path.is_dir():
        path.unlink()
    else:
        shutil.rmtree(path)


class BuildCleanup:
    """What a build here leaves behind and no later build reads, removed
    at the end of a run that succeeded (the user's request of 2026-12-04:
    "uma etapa no buildapk que limpa o lixo de build depois terminar"):

    - everything in vcpkg's buildtrees/ and packages/, in the vcpkg of each
      preset's toolchain (Termux's ~/vcpkg; the PC's $VCPKG_ROOT). The vcpkg
      step already empties them port by port (--clean-buildtrees-after-build,
      --clean-packages-after-build); this sweeps what other installs left
      (another project's, a configure's own vcpkg run). Skipped while any
      vcpkg runs, since the folders are shared;
    - the logs of Gradle's daemons no longer running: this build's part is
      in logs/java-<preset>-<date>.log already.

    Never a cache: not ccache, vcpkg's binary cache (~/.cache/vcpkg/archives)
    or its downloads/, the build dirs (vcpkg_installed and its stamp,
    thinlto-cache/, unitybuild/), Gradle's caches/. Not after a failure
    either: buildtrees/<port>/ holds the logs of the port that failed.
    """

    def __init__(self, vcpkg_roots: Iterable[Path], gradle_home: Path,
                 proc: Path = Path("/proc")) -> None:
        self.vcpkg_roots = list(vcpkg_roots)
        self.gradle_home = gradle_home
        self.proc = proc  # /proc, or a stand-in for the tests.

    def run(self) -> int:
        """Removes them, saying what it freed; the bytes freed."""
        freed = 0
        if self.vcpkg_running():
            print("vcpkg: left as it is (a vcpkg is running, and its "
                  "buildtrees/ and packages/ are shared)")
        else:
            for root in self.vcpkg_roots:
                for name in VCPKG_LEFTOVERS:
                    folder = root / name
                    count, size = self.empty(folder.iterdir()
                                             if folder.is_dir() else [])
                    if count:
                        print(f"vcpkg: {name}/ emptied, {count} folder(s), "
                              f"{size / 1e6:.0f} MB ({folder})")
                    freed += size
        logs = [log for log in self.gradle_home.glob("daemon/*/daemon-*.out.log")
                if self.stopped(log)]
        count, size = self.empty(logs)
        if count:
            print(f"gradle: {count} log(s) of stopped daemons, "
                  f"{size / 1e6:.0f} MB")
        freed += size
        print(f"freed {freed / 1e6:.0f} MB" if freed else
              "nothing to remove")
        return freed

    @staticmethod
    def empty(paths: Iterable[Path]) -> tuple[int, int]:
        """paths removed: how many, and their bytes. One that resists is
        named and left."""
        count = size = 0
        for path in paths:
            try:
                bytes_here = size_of(path)
                remove(path)
            except OSError as error:
                print(f"  could not remove {path}: {error.strerror}")
                continue
            count += 1
            size += bytes_here
        return count, size

    def vcpkg_running(self) -> bool:
        """A vcpkg among the running processes (of this user: Android shows
        no other)."""
        for entry in self.proc.iterdir():
            if not entry.name.isdigit():
                continue
            try:
                argv0 = (entry / "cmdline").read_bytes().split(b"\0")[0]
            except OSError:
                continue
            if os.path.basename(argv0) == b"vcpkg":
                return True
        return False

    def stopped(self, log: Path) -> bool:
        """A daemon log whose daemon is no longer running."""
        found = DAEMON_LOG.fullmatch(log.name)
        return found is not None and not (self.proc / found.group(1)).exists()

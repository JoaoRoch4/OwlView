"""BuildCleanup: what it removes at a run's end, and what it never touches;
and the worker's run, which cleans up only after a build that went well.

Every path is a temporary folder: a stand-in vcpkg, ~/.gradle and /proc.
"""

from __future__ import annotations

import argparse
import contextlib
import io
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from buildapk import worker
from buildapk.cleanup import BuildCleanup
from buildapk.common import Failure
from buildapk.targets import APK, APK_MAX, PC_APK, TERMUX


def write(path: Path, size: int = 10) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"x" * size)
    return path


def running(proc: Path, pid: int, *argv: str) -> None:
    """A process in the stand-in /proc: its folder and its command line."""
    write(proc / str(pid) / "cmdline", 0).write_bytes(
        b"\0".join(arg.encode() for arg in argv) + b"\0")


class CleanupTest(unittest.TestCase):
    def setUp(self) -> None:
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        root = Path(self.folder.name)
        self.vcpkg = root / "vcpkg"
        self.gradle = root / "gradle"
        self.proc = root / "proc"
        self.proc.mkdir()
        # What it says goes to the run's log: here, nowhere.
        self.enterContext(contextlib.redirect_stdout(io.StringIO()))

    def cleanup(self) -> BuildCleanup:
        return BuildCleanup([self.vcpkg], self.gradle, self.proc)

    def test_vcpkg_leftovers_go_and_the_caches_stay(self) -> None:
        write(self.vcpkg / "packages/zlib_arm64-android36/lib/libz.a", 100)
        write(self.vcpkg / "buildtrees/zlib/src/zlib.c", 50)
        write(self.vcpkg / "buildtrees/detect_compiler/config.log", 5)
        kept = [write(self.vcpkg / "downloads/zlib-1.3.2.tar.gz"),
                write(self.vcpkg / "vcpkg"),
                write(self.vcpkg / "scripts/buildsystems/vcpkg.cmake")]
        freed = self.cleanup().run()
        self.assertEqual(freed, 155)
        # The folders stay, empty: vcpkg makes them again anyway.
        self.assertEqual(list((self.vcpkg / "packages").iterdir()), [])
        self.assertEqual(list((self.vcpkg / "buildtrees").iterdir()), [])
        for path in kept:
            self.assertTrue(path.exists(), path)

    def test_a_link_in_the_leftovers_goes_not_what_it_names(self) -> None:
        target = write(Path(self.folder.name) / "elsewhere/keep.txt")
        link = self.vcpkg / "buildtrees/port/src"
        link.parent.mkdir(parents=True)
        link.symlink_to(target.parent, target_is_directory=True)
        self.cleanup().run()
        self.assertFalse(link.is_symlink())
        self.assertTrue(target.exists())

    def test_vcpkg_untouched_while_a_vcpkg_runs(self) -> None:
        # The folders are shared: another project's install may be using them.
        package = write(self.vcpkg / "packages/fmt_arm64-termux/lib/libfmt.a")
        running(self.proc, 4242, "/data/home/vcpkg/vcpkg", "install")
        self.assertEqual(self.cleanup().run(), 0)
        self.assertTrue(package.exists())

    def test_another_process_does_not_hold_vcpkg_back(self) -> None:
        write(self.vcpkg / "packages/fmt_arm64-termux/lib/libfmt.a")
        running(self.proc, 4243, "cmake", "--preset", "android")
        self.assertGreater(self.cleanup().run(), 0)

    def test_gradle_logs_of_stopped_daemons_only(self) -> None:
        daemon = self.gradle / "daemon/9.8.1"
        stopped = write(daemon / "daemon-100.out.log", 30)
        alive = write(daemon / "daemon-200.out.log", 30)
        registry = write(daemon / "registry.bin")
        running(self.proc, 200, "java", "GradleDaemon")
        self.assertEqual(self.cleanup().run(), 30)
        self.assertFalse(stopped.exists())
        self.assertTrue(alive.exists())
        self.assertTrue(registry.exists())

    def test_nothing_there_is_nothing_to_do(self) -> None:
        self.assertEqual(self.cleanup().run(), 0)


class VcpkgRootTest(unittest.TestCase):
    def test_the_presets_toolchain_names_it(self) -> None:
        # Run from the project's root: the real CMakePresets.json.
        self.assertEqual(APK.vcpkg_root(),
                         Path("/data/data/com.termux/files/home/vcpkg"))
        self.assertEqual(TERMUX.vcpkg_root(), APK.vcpkg_root())
        with mock.patch.dict(os.environ, {"VCPKG_ROOT": "/opt/vcpkg"}):
            self.assertEqual(PC_APK.vcpkg_root(), Path("/opt/vcpkg"))


class Probe(worker.Worker):
    """A worker whose steps only say they ran, in order (calls)."""

    def __init__(self, args: argparse.Namespace, run_log: Path,
                 fail: bool) -> None:
        super().__init__(args, [APK, APK_MAX], run_log)
        self.fail = fail
        self.calls: list[str] = []

    def environment(self) -> None:
        pass

    def steps(self) -> None:
        self.calls.append("steps")
        if self.fail:
            raise Failure("a step failed")

    def stop_daemons(self) -> None:
        self.calls.append("stop_daemons")


class WorkerEndTest(unittest.TestCase):
    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.log = Path(folder.name) / "run.log"
        for patch in (mock.patch.object(worker, "detach_from_terminal"),
                      mock.patch.object(worker.signal, "signal"),
                      contextlib.redirect_stdout(io.StringIO()),
                      contextlib.redirect_stderr(io.StringIO())):
            self.enterContext(patch)
        # Never the real one: it would empty Termux's ~/vcpkg.
        self.cleanup = self.enterContext(
            mock.patch.object(worker, "BuildCleanup"))

    def args(self, **given: bool) -> argparse.Namespace:
        return argparse.Namespace(**{"cloud": False, "unfreeze": False,
                                     "check_only": False, **given})

    def test_after_the_daemons_once_it_went_well(self) -> None:
        probe = Probe(self.args(), self.log, fail=False)
        self.cleanup.return_value.run.side_effect = (
            lambda: probe.calls.append("clean_up"))
        self.assertEqual(probe.run(), 0)
        self.assertEqual(probe.calls, ["steps", "stop_daemons", "clean_up"])
        # android and android-max share Termux's vcpkg: swept once.
        self.cleanup.assert_called_once_with(
            [Path("/data/data/com.termux/files/home/vcpkg")],
            worker.GRADLE_HOME)

    def test_not_after_a_failure(self) -> None:
        probe = Probe(self.args(), self.log, fail=True)
        self.assertEqual(probe.run(), 1)
        self.assertEqual(probe.calls, ["steps", "stop_daemons"])
        self.cleanup.assert_not_called()

    def test_not_when_nothing_was_built_here(self) -> None:
        for given in ("cloud", "unfreeze", "check_only"):
            Probe(self.args(**{given: True}), self.log, fail=False).run()
        self.cleanup.assert_not_called()


if __name__ == "__main__":
    unittest.main()

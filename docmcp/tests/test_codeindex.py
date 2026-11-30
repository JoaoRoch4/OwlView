"""When the code index lags the code, and when docmcp may bring it up to
date by itself."""

from __future__ import annotations

import os
import tempfile
import time
import unittest
from collections.abc import Generator
from contextlib import ExitStack, contextmanager
from pathlib import Path
from unittest import mock

from docmcp import codeindex, repo
from docmcp.tests.test_sqlindex import make_db

HOUR = 3600.0


class CodeIndexTest(unittest.TestCase):
    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        (self.root / "src").mkdir()
        (self.root / "logs").mkdir()
        cache = self.root / ".cache" / "codeindex"
        cache.mkdir(parents=True)
        self.db = make_db(cache)
        self.now = time.time()
        os.utime(self.db, (self.now - HOUR, self.now - HOUR))
        self.files: list[str] = []
        self.calls: list[list[str]] = []
        self.phone = False
        stack = ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(mock.patch.object(codeindex, "ROOT", self.root))
        stack.enter_context(mock.patch.object(codeindex, "DB", self.db))
        stack.enter_context(mock.patch.object(codeindex, "LOGS",
                                              self.root / "logs"))
        stack.enter_context(mock.patch.object(repo, "tracked",
                                              self.fake_tracked))
        stack.enter_context(mock.patch.object(repo, "on_phone",
                                              lambda: self.phone))
        self.result = repo.Result(0, "{}")
        stack.enter_context(mock.patch.object(repo, "run", self.fake_run))

    def fake_tracked(self, *patterns: str) -> list[str]:
        del patterns
        return list(self.files)

    def fake_run(self, cmd: list[str], timeout: float = 60,
                 cwd: Path = repo.ROOT) -> repo.Result:
        del timeout, cwd
        self.calls.append(cmd)
        return self.result

    def source(self, path: str, age: float) -> None:
        """A tracked file changed age seconds ago."""
        file = self.root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text("// x\n")
        os.utime(file, (self.now - age, self.now - age))
        self.files.append(path)

    def built(self, folder: str = "build") -> Path:
        binary = self.root / "codeindex" / folder / "codeindex"
        binary.parent.mkdir(parents=True, exist_ok=True)
        binary.write_text("")
        return binary

    @contextmanager
    def skipped(self, reason: str) -> Generator[None]:
        with self.assertRaises(codeindex.Skipped) as caught:
            yield
        self.assertIn(reason, str(caught.exception))
        self.assertEqual(self.calls, [])

    def test_binary_by_side(self) -> None:
        self.assertIsNone(codeindex.binary())
        pc = self.built()
        self.assertEqual(codeindex.binary(), pc)
        self.phone = True
        self.assertIsNone(codeindex.binary())
        phone = self.built("build-termux")
        self.assertEqual(codeindex.binary(), phone)

    def test_fresh_db_is_left_alone(self) -> None:
        self.source("src/lamp.cpp", 2 * HOUR)
        self.built()
        self.assertIsNone(codeindex.why_stale())
        self.assertIsNone(codeindex.ensure())
        self.assertEqual(self.calls, [])

    def test_no_db_is_never_made_here(self) -> None:
        self.db.unlink()
        self.built()
        self.assertEqual(codeindex.why_stale(), "no index yet")
        with self.skipped("codeindex index"):
            codeindex.ensure()
        self.assertFalse(self.db.exists())

    def test_stale_runs_the_binary(self) -> None:
        self.source("src/lamp.cpp", 60)
        self.source("src/other.cpp", 2 * HOUR)
        binary = self.built()
        self.assertEqual(codeindex.why_stale(),
                         "1 file changed since the index")
        self.assertEqual(codeindex.ensure(), "1 file changed since the index")
        self.assertEqual(self.calls, [[str(binary), "index"]])

    def test_on_the_phone_through_native(self) -> None:
        self.phone = True
        self.source("src/lamp.cpp", 60)
        self.built("build-termux")
        codeindex.ensure()
        # Relative: Termux doesn't see the container's paths, only its cwd.
        self.assertEqual(self.calls, [["native",
                                       "codeindex/build-termux/codeindex",
                                       "index"]])

    def test_failed_run_says_why(self) -> None:
        self.source("src/lamp.cpp", 60)
        self.built()
        self.result = repo.Result(1, "codeindex index: database is locked\n")
        with self.assertRaises(repo.DocError) as caught:
            codeindex.ensure()
        self.assertIn("database is locked", str(caught.exception))

    def test_not_built_skips(self) -> None:
        self.source("src/lamp.cpp", 60)
        with self.skipped("codeindex not built"):
            codeindex.ensure()

    def test_many_dirty_skips(self) -> None:
        for n in range(21):
            self.source(f"src/f{n}.cpp", 60)
        self.built()
        self.assertEqual(codeindex.dirty_count(), 21)
        with self.skipped("stale: 21 files dirty, run codeindex index"):
            codeindex.ensure()

    def test_header_of_every_unit_counts_as_all(self) -> None:
        # index.sql: src/lamp.cpp, the one unit, includes src/lamp.h.
        self.source("src/lamp.h", 60)
        self.built()
        self.assertEqual(codeindex.dirty_count(), codeindex.WIDE)
        with self.skipped(f"stale: {codeindex.WIDE} files dirty"):
            codeindex.ensure()

    def test_build_running_skips(self) -> None:
        self.source("src/lamp.cpp", 60)
        self.built()
        log = self.root / "logs" / "buildApk-android-2026-11-30.log"
        log.write_text("05:00 0:01 configure\n")
        with self.skipped("stale: a build is running"):
            codeindex.ensure()
        # Ended, or left behind more than 10 minutes ago: not running.
        log.write_text("05:00 0:01 configure\n05:09 9:00 Done in 9 min\n")
        self.assertFalse(codeindex.build_running())
        log.write_text("05:00 0:01 configure\n")
        os.utime(log, (self.now - 11 * 60, self.now - 11 * 60))
        self.assertFalse(codeindex.build_running())


if __name__ == "__main__":
    unittest.main()

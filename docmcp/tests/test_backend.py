"""Which index docmcp answers from: the code index's database or Doxygen's
XML, and why."""

from __future__ import annotations

import os
import tempfile
import unittest
from contextlib import ExitStack
from pathlib import Path
from unittest import mock

from buildmcp import phone
from docmcp import backend, codeindex, repo
from docmcp.tests.test_sqlindex import make_db


class ChooseTest(unittest.TestCase):
    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        cache = self.root / ".cache" / "codeindex"
        cache.mkdir(parents=True)
        self.db = make_db(cache)
        self.bin: Path | None = self.root / "codeindex"
        self.stale: str | None = None
        self.problems: list[str] = []
        self.ensured: list[bool] = []
        self.ensure_does: Exception | str | None = None
        self.on_phone = True
        stack = ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(mock.patch.dict(os.environ, clear=False))
        os.environ.pop("DOCMCP_BACKEND", None)
        stack.enter_context(mock.patch.object(codeindex, "DB", self.db))
        stack.enter_context(mock.patch.object(codeindex, "binary",
                                              lambda: self.bin))
        stack.enter_context(mock.patch.object(codeindex, "why_stale",
                                              lambda: self.stale))
        stack.enter_context(mock.patch.object(codeindex, "ensure",
                                              self.fake_ensure))
        stack.enter_context(mock.patch.object(repo, "on_phone",
                                              lambda: self.on_phone))
        stack.enter_context(mock.patch.object(
            phone, "state",
            lambda: phone.PhoneState(problems=list(self.problems))))

    def fake_ensure(self) -> str | None:
        self.ensured.append(True)
        if isinstance(self.ensure_does, Exception):
            raise self.ensure_does
        return self.ensure_does

    def test_forced_doxygen(self) -> None:
        os.environ["DOCMCP_BACKEND"] = "doxygen"
        name, why = backend.choose()
        self.assertEqual(name, "doxygen")
        self.assertIn("DOCMCP_BACKEND", why)
        self.assertEqual(self.ensured, [])

    def test_no_binary_no_db_is_doxygen(self) -> None:
        self.db.unlink()
        self.bin = None
        self.assertEqual(backend.choose(),
                         ("doxygen", "codeindex not built"))
        self.assertEqual(self.ensured, [])

    def test_binary_but_no_db_is_doxygen(self) -> None:
        # The first index is made by hand; until then, Doxygen.
        self.db.unlink()
        self.stale = "no index yet"
        name, why = backend.choose()
        self.assertEqual(name, "doxygen")
        self.assertIn("codeindex index", why)
        self.assertEqual(self.ensured, [])

    def test_hot_phone_keeps_old_db(self) -> None:
        self.stale = "3 files changed since the index"
        self.problems = [("thermal status 3 (moderate or worse): the phone "
                          "is hot")]
        name, why = backend.choose()
        self.assertEqual(name, "codeindex")
        self.assertIn("phone hot, not indexing", why)
        self.assertIn("3 files changed", why)
        self.assertEqual(self.ensured, [])

    def test_unknown_heat_still_indexes(self) -> None:
        self.stale = "1 file changed since the index"
        self.problems = [("adb has no device: heat unknown (connect with "
                          "`native --adb`)")]
        self.ensure_does = "1 file changed since the index"
        name, _ = backend.choose()
        self.assertEqual(name, "codeindex")
        self.assertEqual(self.ensured, [True])

    def test_pc_never_asks_the_phone(self) -> None:
        self.on_phone = False
        self.stale = "1 file changed since the index"

        def no_state() -> phone.PhoneState:
            raise AssertionError("phone.state() on the PC")

        with mock.patch.object(phone, "state", no_state):
            self.assertEqual(backend.choose()[0], "codeindex")
        self.assertEqual(self.ensured, [True])

    def test_skipped_keeps_old_db(self) -> None:
        self.stale = "40 files changed since the index"
        self.ensure_does = codeindex.Skipped(
            "stale: 40 units to reread (about 90 s), run codeindex index")
        name, why = backend.choose()
        self.assertEqual(name, "codeindex")
        self.assertIn("run codeindex index", why)

    def test_failed_index_falls_back_to_old_db(self) -> None:
        self.stale = "1 file changed since the index"
        self.ensure_does = repo.DocError(
            "codeindex index failed (exit 1): database is locked")
        name, why = backend.choose()
        self.assertEqual(name, "codeindex")
        self.assertIn("database is locked", why)

    def test_reindexed(self) -> None:
        self.stale = "2 files changed since the index"
        self.ensure_does = "2 files changed since the index"
        self.assertEqual(backend.choose(), (
            "codeindex", "indexed again (2 files changed since the index)"))

    def test_fresh_db(self) -> None:
        self.assertEqual(backend.choose(), ("codeindex", "current"))
        self.assertEqual(self.ensured, [])


class RealEnsureTest(unittest.TestCase):
    """choose() over the real codeindex.ensure: when it skips, the binary
    never runs."""

    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        (self.root / "logs").mkdir()
        cache = self.root / ".cache" / "codeindex"
        cache.mkdir(parents=True)
        self.db = make_db(cache)
        binary = self.root / "codeindex" / "build" / "codeindex"
        binary.parent.mkdir(parents=True)
        binary.write_text("")
        self.calls: list[list[str]] = []
        stack = ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(mock.patch.dict(os.environ, clear=False))
        os.environ.pop("DOCMCP_BACKEND", None)
        stack.enter_context(mock.patch.object(codeindex, "ROOT", self.root))
        stack.enter_context(mock.patch.object(codeindex, "DB", self.db))
        stack.enter_context(mock.patch.object(codeindex, "LOGS",
                                              self.root / "logs"))
        stack.enter_context(mock.patch.object(repo, "on_phone",
                                              lambda: False))
        stack.enter_context(mock.patch.object(repo, "run", self.fake_run))
        old = self.db.stat().st_mtime - 3600
        os.utime(self.db, (old, old))

    def fake_run(self, cmd: list[str], timeout: float = 60,
                 cwd: Path = repo.ROOT) -> repo.Result:
        del timeout, cwd
        self.calls.append(cmd)
        return repo.Result(0, "")

    def track(self, paths: list[str]) -> None:
        for path in paths:
            (self.root / path).parent.mkdir(parents=True, exist_ok=True)
            (self.root / path).write_text("// x\n")

        def tracked(*patterns: str) -> list[str]:
            del patterns
            return list(paths)

        self.enterContext(mock.patch.object(repo, "tracked", tracked))

    def test_many_dirty_skips(self) -> None:
        self.track([f"src/u{n}.cpp" for n in range(30)])
        name, why = backend.choose()
        self.assertEqual(name, "codeindex")
        self.assertIn("run codeindex index", why)
        self.assertEqual(self.calls, [])

    def test_build_running_skips(self) -> None:
        self.track(["src/lamp.cpp"])
        (self.root / "logs" / "buildApk-android-x.log").write_text(
            "[10:00 0:12] building\n")
        name, why = backend.choose()
        self.assertEqual(name, "codeindex")
        self.assertIn("a build is running", why)
        self.assertEqual(self.calls, [])


if __name__ == "__main__":
    unittest.main()

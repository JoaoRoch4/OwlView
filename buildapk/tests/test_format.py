"""cmake/format.py: the sources it hands clang-format (stdlib unittest).

Run from the project's root, with the others:
  python3 -m unittest discover -s buildapk/tests -t .
"""

from __future__ import annotations

import importlib.util
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
_spec = importlib.util.spec_from_file_location(
    "format_sources", ROOT / "cmake" / "format.py")
assert _spec is not None and _spec.loader is not None
format_sources = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(format_sources)


def git(folder: str, *args: str) -> None:
    """A git command in folder, quiet; a failure fails the test."""
    subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t",
                    *args], cwd=folder, check=True, capture_output=True)


class FormatSourcesTest(unittest.TestCase):
    def test_a_tracked_file_deleted_here_is_left_out(self) -> None:
        # 2026-12-03: buildInteractive/ deleted from the working tree but
        # still in git's index; clang-format got its paths and every build
        # stopped with "No such file or directory".
        with tempfile.TemporaryDirectory() as folder:
            git(folder, "init", "-q")
            for name in ("kept.cpp", "gone.cpp", "gone.h"):
                Path(folder, name).write_text("int x;\n")
            git(folder, "add", ".")
            git(folder, "commit", "-q", "-m", "x")
            Path(folder, "gone.cpp").unlink()
            Path(folder, "gone.h").unlink()
            Path(folder, "new.cc").write_text("int y;\n")  # Not yet added.
            self.assertEqual(sorted(format_sources.sources(folder)),
                             ["kept.cpp", "new.cc"])

    def test_nothing_to_format_runs_nothing(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            git(folder, "init", "-q")
            ran = subprocess.run(
                [sys.executable, str(ROOT / "cmake" / "format.py"), folder,
                 "/nonexistent/clang-format"], capture_output=True)
            self.assertEqual(ran.returncode, 0)


if __name__ == "__main__":
    unittest.main()

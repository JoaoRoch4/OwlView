"""The buildapk package's own tests (stdlib unittest; Termux has no pytest).

Run from the project's root, on either side:
  python3 -m unittest discover -s buildapk/tests -t .
"""

from __future__ import annotations

import argparse
import json
import os
import tempfile
import unittest
from collections.abc import Callable
from pathlib import Path
from unittest import mock

from buildapk import cloud
from buildapk.checks import Sources
from buildapk.cli import make_parser
from buildapk.common import worker_command
from buildapk.java import gradle_properties


class CommandLineTest(unittest.TestCase):
    def test_every_option_has_help_and_a_letter_of_its_own(self) -> None:
        parser = make_parser()
        letters: list[str] = []
        for action in parser._actions:  # pyright: ignore[reportPrivateUsage]
            hidden = action.help == argparse.SUPPRESS
            if "--native-rerun" not in action.option_strings and not hidden:
                self.assertTrue(action.help, action.option_strings)
            letters += [o for o in action.option_strings if len(o) == 2]
        self.assertEqual(len(letters), len(set(letters)))

    def test_letters_combine(self) -> None:
        parser = make_parser()
        args = parser.parse_args(["-bxl"])
        self.assertTrue(args.no_boost and args.max_optimization and args.log)
        args = parser.parse_args(["-xj4"])
        self.assertEqual(args.jobs, 4)
        args = parser.parse_args(["-xka", "-o", "ytdlp", "-o", "x.py"])
        self.assertEqual(args.only, ["ytdlp", "x.py"])
        self.assertTrue(args.check_only and args.ast)


class WatchTest(unittest.TestCase):
    def test_each_step_once_as_it_ends(self) -> None:
        def frame(done: int, failed: int = -1) -> list[str]:
            steps = ["Set up job", "Build", "Upload"]
            lines = ["Refreshing run status every 15 seconds.\n", "\n",
                     "* main Build APK · 1\n", "Triggered via push now\n",
                     "JOBS\n", "* apk (ID 9)\n"]
            for i, name in enumerate(steps):
                mark = "✓" if i < done else "X" if i == failed else "*"
                lines.append(f"  {mark} {name}\n")
            return lines

        shown: list[str] = []
        frames = frame(0) + frame(1) + frame(1) + frame(1, failed=1)

        def fake(args: list[str], show: Callable[[str], bool] = lambda _: True,
                 cwd: Path | None = None) -> tuple[int, list[str]]:
            del args, cwd
            for line in frames:
                if show(line):
                    shown.append(line)
            return 1, frames

        with mock.patch.object(cloud, "stream", fake), \
                mock.patch("builtins.print") as printed:
            self.assertEqual(cloud.watch_run("1"), 1)
        steps = [str(call.args[0]) for call in printed.call_args_list
                 if " ✓ " in str(call.args[0]) or " X " in str(call.args[0])]
        self.assertEqual(len(steps), 2)  # Set up job ✓, Build X: once each.
        self.assertIn("✓ Set up job", steps[0])
        self.assertIn("X Build", steps[1])
        self.assertNotIn("Refreshing run status every 15 seconds.\n", shown)
        self.assertEqual(shown.count("JOBS\n"), 1)


class SourcesTest(unittest.TestCase):
    def test_a_database_through_another_path_to_the_project(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            real = Path(folder, "project")
            (real / "src").mkdir(parents=True)
            (real / "src/a.cpp").write_text('#include "a.h"\n')
            (real / "src/a.h").write_text("")
            link = Path(folder, "link")
            link.symlink_to(real)
            build = real / "build"
            build.mkdir()
            (build / "compile_commands.json").write_text(json.dumps([{
                "directory": str(link / "build"), "file": "../src/a.cpp",
                "command": "ccache clang++ -c ../src/a.cpp -o a.o"}]))
            cwd = os.getcwd()
            os.chdir(real)
            try:
                sources = Sources(Path("build"))
            finally:
                os.chdir(cwd)
            self.assertEqual([Path(p).name for p in sources.entries], ["a.cpp"])
            self.assertEqual([Path(p).name for p in sources.headers], ["a.h"])


class WorkerCommandTest(unittest.TestCase):
    def test_the_elf_only_while_newer_than_every_source(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            cwd = os.getcwd()
            os.chdir(folder)
            try:
                Path("buildapk").mkdir()
                Path("buildApk.py").write_text("")
                Path("buildapk/common.py").write_text("")
                self.assertEqual(worker_command()[1:], ["buildApk.py"])
                Path("buildApk-termux").write_text("")
                os.utime("buildApk-termux", (2e9, 2e9))
                self.assertEqual(worker_command(), ["./buildApk-termux"])
                os.utime("buildapk/common.py", (3e9, 3e9))  # Edited since.
                self.assertEqual(worker_command()[1:], ["buildApk.py"])
            finally:
                os.chdir(cwd)


class GradlePropertiesTest(unittest.TestCase):
    def test_pairs_comments_and_a_missing_file(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder, "gradle.properties")
            path.write_text("# a comment\n! another\n\norg.gradle.jvmargs="
                            "-Xmx1536m -Dx=y\n  android.useAndroidX = true\n")
            self.assertEqual(gradle_properties(path), {
                "org.gradle.jvmargs": "-Xmx1536m -Dx=y",
                "android.useAndroidX": "true"})
            self.assertEqual(gradle_properties(Path(folder, "none")), {})


if __name__ == "__main__":
    unittest.main()

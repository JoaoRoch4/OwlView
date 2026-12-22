#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""cmake/unity_blocks.py: the unity blocks stay as they are from one build to
the next (the user, 2026-12-22: "ele sempre recompila os blocos Unity, mesmo
que você não tenha mexido em nada"), and a file alone joins a block. The
packer runs as cmake/unity.cmake runs it: once at the configure, once after
each build, with the times ninja's log would hold.

    tst_unity_blocks.py <path to cmake/unity_blocks.py>
"""

from __future__ import annotations

import os
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else Path(
    __file__).resolve().parents[1] / "cmake" / "unity_blocks.py"

GROUP = re.compile(
    r"set_source_files_properties\((.*?)\n.*?UNITY_GROUP (\w+)\)", re.S)


class TestUnityBlocks(unittest.TestCase):
    def setUp(self) -> None:
        self.dir = tempfile.TemporaryDirectory()
        self.root = Path(self.dir.name)
        self.build = self.root / "build"
        self.build.mkdir()
        self.state = self.build / "unitybuild" / "blocks.tsv"
        self.out = self.build / "blocks.cmake"
        self.sources: list[Path] = []

    def tearDown(self) -> None:
        self.dir.cleanup()

    def source(self, name: str, size: int, text: str = "") -> Path:
        path = self.root / f"{name}.cpp"
        path.write_text(text + "\n//" + "x" * (size - len(text) - 3))
        self.sources.append(path)
        return path

    def run_packer(self, *more: str) -> None:
        listing = self.build / "sources.txt"
        listing.write_text("budget cpp 1000 4\n" + "".join(
            f"App\tcpp\t{p}\t{p}\n" for p in self.sources))
        subprocess.run([sys.executable, str(SCRIPT), str(listing),
                        str(self.out), str(self.build / "report.txt"),
                        "--state", str(self.state), "--build", str(self.build),
                        *more], check=True)

    def configure(self) -> dict[str, set[str]]:
        """The blocks: each one's name and its members' stems."""
        self.run_packer()
        return {name: {Path(p).stem for p in re.findall(r'"([^"]+)"', paths)}
                for paths, name in GROUP.findall(self.out.read_text())}

    def compiled(self, blocks: dict[str, set[str]], seconds: float) -> None:
        """A build in which every block compiled, each in seconds."""
        with open(self.build / ".ninja_log", "a", encoding="utf-8") as log:
            for name in blocks:
                output = f"CMakeFiles/App.dir/Unity/unity_{name}_cxx.cxx.o"
                (self.build / output).parent.mkdir(parents=True, exist_ok=True)
                (self.build / output).write_text("")
                newer = self.out.stat().st_mtime + 1
                os.utime(self.build / output, (newer, newer))
                log.write(f"0\t{int(seconds * 1000)}\t0\t{output}\tx\n")
        self.run_packer("--times")

    def test_times_never_move_a_block(self) -> None:
        for index in range(12):
            self.source(f"f{index:02}", 400)
        first = self.configure()
        # Each block takes another time in each build: a slow one first (the
        # phone hot), which left room for the others to merge.
        for seconds in (40.0, 9.0, 60.0, 5.0):
            blocks = dict(first)
            slow = sorted(blocks)[0]
            self.compiled({slow: blocks[slow]}, seconds * 4)
            self.compiled({k: v for k, v in blocks.items() if k != slow},
                          seconds)
            self.assertEqual(self.configure(), first)
        self.assertIn("\t5.0\t", self.state.read_text())

    def test_clean_build_keeps_the_blocks(self) -> None:
        for index in range(12):
            self.source(f"f{index:02}", 400)
        first = self.configure()
        self.compiled(first, 10.0)
        # maestro's -c: everything but unitybuild/ goes.
        (self.build / ".ninja_log").unlink()
        self.out.unlink()
        self.assertEqual(self.configure(), first)

    def test_new_file_joins_one_block(self) -> None:
        for index in range(6):
            self.source(f"f{index}", 400)
        self.source("g", 500)
        first = self.configure()
        self.source("a_new", 100)
        second = self.configure()
        self.assertNotIn({"a_new"}, second.values())
        changed = [m for m in first.values() if m not in second.values()]
        self.assertEqual(len(changed), 1)

    def test_old_single_blocks_join_once(self) -> None:
        paths = [self.source(f"f{i}", 200) for i in range(4)]
        self.state.parent.mkdir()
        self.state.write_text("# the state of before 2026-12-22\n" + "".join(
            f"App\tcpp\t-\t{p}\n" for p in paths))
        first = self.configure()
        self.assertEqual(list(first.values()), [{"f0", "f1", "f2", "f3"}])
        self.assertEqual(self.configure(), first)

    def test_big_files_and_clashing_names_stay_apart(self) -> None:
        self.source("big", 1500)
        self.source("one", 200, "static int same = 1;")
        self.source("two", 200, "static int same = 2;")
        blocks = self.configure()
        self.assertIn({"big"}, blocks.values())
        self.assertEqual(len(blocks), 3)
        self.assertEqual(self.configure(), blocks)

    def test_a_grown_file_moves_nothing(self) -> None:
        for index in range(6):
            self.source(f"f{index}", 300)
        first = self.configure()
        self.sources[0].write_text("//" + "x" * 5000)
        self.assertEqual(self.configure(), first)


if __name__ == "__main__":
    unittest.main()

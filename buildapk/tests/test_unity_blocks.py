"""cmake/unity_blocks.py: the file-local names it reads, and how it packs the
unity blocks (stdlib unittest).

Run from the project's root, with the others:
  python3 -m unittest discover -s buildapk/tests -t .
"""

from __future__ import annotations

import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
_spec = importlib.util.spec_from_file_location(
    "unity_blocks", ROOT / "cmake" / "unity_blocks.py")
assert _spec is not None and _spec.loader is not None
unity_blocks = importlib.util.module_from_spec(_spec)
sys.modules["unity_blocks"] = unity_blocks
_spec.loader.exec_module(unity_blocks)

SOURCE = '''
#include "a.h"
#define LOCAL_MACRO 1

namespace {

// A comment with { braces } and a name(.
struct Info {
  int x;
};

constexpr char kPrint[] = "{ not a block }";
const QString kRaw = QStringLiteral(R"(x { y)");
using Node = Tree::Node;
using documents::treeOf;
enum Kind { kFirst, kSecond };
enum class Mode { kOn, kOff };

QString translate(const char* text) {
  if (text) { return {}; }
  return QString::fromUtf8(text);
}

template <typename T>
T clampTo(T value) {
  return value;
}

const auto lambda = [](int a) { return a; };

}  // namespace

namespace ytdlp {
namespace {
QString context() { return {}; }
}  // namespace

QString version() { return context(); }
}  // namespace ytdlp

static int counter = 0;

void Owner::method() {
  int local = 0;
}

int Owner::staticMember = 1;
'''


class LocalNamesTest(unittest.TestCase):
    def test_reads_what_a_block_would_share(self) -> None:
        self.assertEqual(
            unity_blocks.local_names(SOURCE),
            {"#LOCAL_MACRO", "Info", "kPrint", "kRaw", "Node", "treeOf",
             "Kind", "kFirst", "kSecond", "Mode", "translate", "clampTo",
             "lambda", "context", "counter"})


def source(path: str, size: int, *names: str) -> object:
    return unity_blocks.Source(path, size, set(names))


class PackTest(unittest.TestCase):
    def members(self, blocks: list[object]) -> list[list[str]]:
        return [[Path(m.path).name for m in b.members]  # type: ignore
                for b in blocks]

    def test_the_bigger_the_files_the_fewer_in_a_block(self) -> None:
        blocks = unity_blocks.pack([
            source("/s/a.cpp", 30), source("/s/b.cpp", 30),
            source("/s/c.cpp", 100), source("/s/d.cpp", 5),
            source("/s/e.cpp", 5), source("/s/f.cpp", 5),
            source("/s/g.cpp", 5)], 64, 3)
        self.assertEqual(self.members(blocks),
                         [["a.cpp", "b.cpp"], ["c.cpp"],
                          ["d.cpp", "e.cpp", "f.cpp"], ["g.cpp"]])

    def test_files_sharing_a_name_go_apart(self) -> None:
        blocks = unity_blocks.pack([
            source("/s/a.cpp", 1, "context"), source("/s/b.cpp", 1, "context"),
            source("/s/c.cpp", 1, "other")], 64, 8)
        self.assertEqual(self.members(blocks),
                         [["a.cpp", "c.cpp"], ["b.cpp"]])

    def test_blocks_are_named_after_their_first_member(self) -> None:
        blocks = unity_blocks.pack([
            source("/b/.rcc/qmlcache/MediaPlayer_Main_qml.cpp", 1),
            source("/s/zeta.cpp", 1)], 64, 1)
        self.assertEqual([b.name for b in blocks],  # type: ignore
                         ["MediaPlayer_Main", "zeta"])

    def test_writes_each_sources_group(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            a = Path(folder, "a.cpp")
            a.write_text("namespace {\nint helper() { return 1; }\n}\n")
            b = Path(folder, "b.cpp")
            b.write_text("namespace {\nint helper() { return 2; }\n}\n")
            listing = Path(folder, "sources.txt")
            listing.write_text("budget cpp 1000 8\n"
                               f"App\tcpp\t{a}\t{a}\n"
                               f"App\tcpp\t{b}\t{b}\n"
                               f"App\tcpp\t{folder}/gone.cpp\t"
                               f"{folder}/gone.cpp\n")
            out, report = Path(folder, "blocks.cmake"), Path(folder, "r.txt")
            argv = sys.argv
            sys.argv = ["unity_blocks.py", str(listing), str(out), str(report)]
            try:
                unity_blocks.main()
            finally:
                sys.argv = argv
            cmake = out.read_text()
            notes = report.read_text()
        self.assertIn(f'"{a}"\n    TARGET_DIRECTORY App\n'
                      "    PROPERTIES UNITY_GROUP cpp_a)", cmake)
        self.assertIn("UNITY_GROUP cpp_b)", cmake)
        self.assertIn("apart: a.cpp / b.cpp: helper", notes)


def block(seconds: float | None, *paths: str, names: str = "",
          size: int = 1) -> object:
    members = [unity_blocks.Source(p, size, set(names.split()) if names
                                   else set()) for p in paths]
    made = unity_blocks.Block("", members, seconds)
    unity_blocks._name(made)  # type: ignore
    return made


def names_of(blocks: list[object]) -> list[list[str]]:
    return sorted([[Path(m.path).name for m in b.members]  # type: ignore
                   for b in blocks])


class MergeTest(unittest.TestCase):
    """Fast blocks join whole (the user's request of 2026-11-23)."""

    def test_fast_blocks_join_whole_within_the_time(self) -> None:
        blocks = unity_blocks.merge([
            block(8, "/s/a.cpp", "/s/b.cpp"), block(9, "/s/c.cpp"),
            block(10, "/s/d.cpp"), block(90, "/s/e.cpp")], 30, 64, 8)
        self.assertEqual(names_of(blocks), [
            ["a.cpp", "b.cpp", "c.cpp", "d.cpp"], ["e.cpp"]])
        joined = [b for b in blocks if len(b.members) == 4][0]  # type: ignore
        self.assertEqual(joined.seconds, 27)  # type: ignore
        self.assertEqual(joined.name, "a")  # type: ignore

    def test_blocks_without_a_time_stay(self) -> None:
        blocks = unity_blocks.merge([
            block(None, "/s/a.cpp"), block(None, "/s/b.cpp"),
            block(5, "/s/c.cpp")], 60, 64, 8)
        self.assertEqual(names_of(blocks),
                         [["a.cpp"], ["b.cpp"], ["c.cpp"]])

    def test_a_shared_name_keeps_blocks_apart(self) -> None:
        blocks = unity_blocks.merge([
            block(5, "/s/a.cpp", names="helper"),
            block(5, "/s/b.cpp", names="helper"),
            block(5, "/s/c.cpp")], 60, 64, 8)
        self.assertEqual(names_of(blocks), [["a.cpp", "c.cpp"], ["b.cpp"]])

    def test_the_ceiling_bounds_a_merged_block(self) -> None:
        # Bytes: CEILING times the budget (4 x 10).
        blocks = unity_blocks.merge([
            block(1, "/s/a.cpp", size=30), block(1, "/s/b.cpp", size=30)],
            60, 10, 8)
        self.assertEqual(names_of(blocks), [["a.cpp"], ["b.cpp"]])
        # Members: CEILING times the cap (4 x 1).
        blocks = unity_blocks.merge([
            block(1, "/s/a.cpp", "/s/b.cpp", "/s/c.cpp"),
            block(1, "/s/d.cpp", "/s/e.cpp")], 60, 64, 1)
        self.assertEqual(len(blocks), 2)

    def test_the_same_blocks_merge_the_same_way(self) -> None:
        def run() -> list[list[str]]:
            return names_of(unity_blocks.merge([
                block(7, "/s/d.cpp"), block(7, "/s/a.cpp"),
                block(7, "/s/c.cpp"), block(7, "/s/b.cpp")], 14, 64, 8))
        self.assertEqual(run(), run())
        self.assertEqual(run(), [["a.cpp", "b.cpp"], ["c.cpp", "d.cpp"]])


class KeptBlocksTest(unittest.TestCase):
    """The old blocks stay as they were: ccache finds them again."""

    def kept(self, seconds: float | None, *paths: str) -> object:
        return unity_blocks.Kept("App", "cpp", seconds, list(paths))

    def test_a_new_file_leaves_the_old_blocks_alone(self) -> None:
        sources = [unity_blocks.Source(f"/s/{n}.cpp", 10, set())
                   for n in "abcd"]
        blocks = unity_blocks.plan_target(sources, [
            self.kept(40, "/s/a.cpp", "/s/c.cpp"),
            self.kept(30, "/s/d.cpp")], 64, 8)
        self.assertEqual(names_of(blocks),
                         [["a.cpp", "c.cpp"], ["b.cpp"], ["d.cpp"]])
        times = {b.name: b.seconds for b in blocks}  # type: ignore
        self.assertEqual(times, {"a": 40, "b": None, "d": 30})

    def test_a_gone_file_leaves_its_block_without_a_time(self) -> None:
        sources = [unity_blocks.Source("/s/a.cpp", 10, set())]
        blocks = unity_blocks.plan_target(
            sources, [self.kept(40, "/s/a.cpp", "/s/gone.cpp")], 64, 8)
        self.assertEqual(names_of(blocks), [["a.cpp"]])
        self.assertIsNone(blocks[0].seconds)  # type: ignore

    def test_a_block_whose_members_now_clash_is_packed_again(self) -> None:
        sources = [unity_blocks.Source("/s/a.cpp", 10, {"helper"}),
                   unity_blocks.Source("/s/b.cpp", 10, {"helper"})]
        blocks = unity_blocks.plan_target(
            sources, [self.kept(40, "/s/a.cpp", "/s/b.cpp")], 64, 8)
        self.assertEqual(names_of(blocks), [["a.cpp"], ["b.cpp"]])


class MeasuredTest(unittest.TestCase):
    def test_reads_the_blocks_times_from_ninjas_log(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            build = Path(folder)
            unity = build / "CMakeFiles/App.dir/Unity"
            unity.mkdir(parents=True)
            for name in ("a", "b", "c"):
                (unity / f"unity_cpp_{name}_cxx.cxx.o").write_text("")
            old = build / "MediaPlayer/CMakeFiles/MediaPlayer.dir/Unity"
            old.mkdir(parents=True)
            stale = old / "unity_qml_MediaPlayer_Main_cxx.cxx.o"
            stale.write_text("")
            import os
            os.utime(stale, (1, 1))
            (build / ".ninja_log").write_text(
                "# ninja log v7\n"
                "0\t20000\t0\tCMakeFiles/App.dir/Unity/unity_cpp_a_cxx.cxx.o\tx\n"
                # A later entry wins.
                "0\t45000\t0\tCMakeFiles/App.dir/Unity/unity_cpp_a_cxx.cxx.o\tx\n"
                # A ccache hit says nothing about the block.
                "0\t900\t0\tCMakeFiles/App.dir/Unity/unity_cpp_b_cxx.cxx.o\tx\n"
                "0\t12500\t0\tCMakeFiles/App.dir/Unity/unity_cpp_c_cxx.cxx.o\tx\n"
                # Compiled before the plan: another block of that name.
                "0\t30000\t0\tMediaPlayer/CMakeFiles/MediaPlayer.dir/Unity/"
                "unity_qml_MediaPlayer_Main_cxx.cxx.o\tx\n"
                "0\t30000\t0\tCMakeFiles/App.dir/app.cpp.o\tx\n")
            times = unity_blocks.measured(build, 1000)
        self.assertEqual(times, {("App", "cpp", "a"): 45.0,
                                 ("App", "cpp", "c"): 12.5})


class RunTest(unittest.TestCase):
    def test_a_build_merges_the_fast_blocks_at_the_next_configure(
            self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            listing = root / "sources.txt"
            lines = ["budget cpp 10 1"]
            for name in "abc":
                path = root / f"{name}.cpp"
                path.write_text(f"int {name}();\n")
                lines.append(f"App\tcpp\t{path}\t{path}")
            listing.write_text("\n".join(lines) + "\n")
            out, report = root / "blocks.cmake", root / "report.txt"
            state, replan = root / ".unity/build.tsv", root / "replan"
            args = [str(listing), str(out), str(report), "--state",
                    str(state), "--build", str(root)]
            unity_blocks.run(list(args))
            first = out.read_text()
            self.assertEqual(first.count("UNITY_GROUP"), 3)
            # The build: a and b fast, c the slowest.
            unity = root / "CMakeFiles/App.dir/Unity"
            unity.mkdir(parents=True)
            log = ["# ninja log v7"]
            for name, ms in (("a", 10000), ("b", 12000), ("c", 60000)):
                (unity / f"unity_cpp_{name}_cxx.cxx.o").write_text("")
                log.append(f"0\t{ms}\t0\tCMakeFiles/App.dir/Unity/"
                           f"unity_cpp_{name}_cxx.cxx.o\tx")
            (root / ".ninja_log").write_text("\n".join(log) + "\n")
            unity_blocks.run(args + ["--replan", str(replan)])
            self.assertTrue(replan.is_file())
            self.assertEqual(out.read_text(), first)
            # The next configure (as after -c: no ninja log) merges them.
            (root / ".ninja_log").unlink()
            unity_blocks.run(list(args))
            merged = out.read_text()
            self.assertEqual(merged.count("UNITY_GROUP"), 2)
            self.assertIn(f'"{root}/a.cpp" "{root}/b.cpp"', merged)
            # Once merged, a build has nothing more to merge.
            replan.unlink()
            unity_blocks.run(args + ["--replan", str(replan)])
            self.assertFalse(replan.exists())
            unity_blocks.run(list(args))
            self.assertEqual(out.read_text(), merged)


if __name__ == "__main__":
    unittest.main()

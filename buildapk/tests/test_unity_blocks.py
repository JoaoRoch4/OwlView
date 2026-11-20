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


if __name__ == "__main__":
    unittest.main()

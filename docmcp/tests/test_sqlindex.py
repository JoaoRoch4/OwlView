"""The code index's database (codeindex/) read as a model.Index: the same
classes, members and files the Doxygen XML gives."""

from __future__ import annotations

import sqlite3
import tempfile
import unittest
from contextlib import closing
from pathlib import Path

from docmcp import model, sqlindex

SQL = Path(__file__).parent / "fixtures" / "index.sql"


def make_db(folder: Path) -> Path:
    """index.sql run into a database file under folder."""
    db = folder / "index.db"
    with closing(sqlite3.connect(db)) as conn:
        conn.executescript(SQL.read_text("utf-8"))
    return db


class SqlIndexTest(unittest.TestCase):
    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.db = make_db(Path(folder.name))
        self.index = sqlindex.load(self.db)

    def test_find_class_and_members(self) -> None:
        self.assertEqual(self.index.db, self.db)
        [lamp] = self.index.find("Lamp")
        self.assertEqual((lamp.kind, lamp.refid), ("class", "c:@S@Lamp"))
        self.assertEqual(lamp.bases, ["QObject"])
        self.assertEqual(lamp.derived, ["DeskLamp"])
        # The brief, then the rest of the comment without it.
        self.assertEqual(lamp.brief, "The light.")
        self.assertEqual(lamp.detail, "Kept in `lamp/<id>.json`.")
        self.assertEqual((lamp.file, lamp.line), ("src/lamp.h", 7))
        groups: dict[str, list[str]] = {}
        for member in lamp.members:
            group = model.SECTIONS.get(member.section, member.section)
            groups.setdefault(group, []).append(member.signature)
        self.assertEqual(groups["properties"],
                         ["int level READ level WRITE setLevel "
                          "NOTIFY levelChanged"])
        self.assertEqual(groups["signals"], ["void levelChanged(int level)"])
        self.assertEqual(groups["methods"],
                         ["void glow(int ms)", "void glow(int ms, int times)",
                          "bool event(int e) override"])
        self.assertEqual(groups["private-attrib"], ["int level_ = 0"])
        # Each overload is a member of its own, with its own comment.
        glows = [m for m in lamp.members if m.name == "glow"]
        self.assertEqual([(m.line, m.brief, m.detail) for m in glows],
                         [(12, "Glows once for `ms` milliseconds.", ""),
                          (14, "Glows `times` times.",
                           "Each lasts `ms` milliseconds.")])
        event = next(m for m in lamp.members if m.name == "event")
        self.assertEqual((event.kind, event.virtual, event.documented),
                         ("function", True, False))
        signal = next(m for m in lamp.members if m.section == "signal")
        self.assertEqual((signal.kind, signal.name), ("signal",
                                                      "levelChanged"))
        level = next(m for m in lamp.members if m.name == "level_")
        self.assertEqual((level.kind, level.protection),
                         ("variable", "private"))

    def test_file_compound(self) -> None:
        header = self.index.file("src/lamp.h")
        assert header is not None
        self.assertEqual((header.kind, header.name), ("file", "lamp.h"))
        self.assertEqual(header.inner, ["Lamp"])
        # Free functions belong to their file, not to a class.
        self.assertEqual([(m.name, m.section, m.kind) for m in header.members],
                         [("lampCount", "func", "function")])
        source = self.index.file("lamp.cpp")
        assert source is not None
        self.assertEqual(source.inner, ["(anonymous namespace)::Glow"])

    def test_tree_like_doxygen(self) -> None:
        tree = self.index.tree("DeskLamp", 2)
        self.assertEqual(tree["bases"],
                         [{"name": "Lamp", "bases": [
                             {"name": "QObject", "bases": []}]}])
        down = self.index.tree("Lamp", 1)
        self.assertEqual(down["derived"], [{"name": "DeskLamp"}])

    def test_anonymous_namespace_last(self) -> None:
        # Clang's spelling of what Doxygen calls anonymous_namespace{...}.
        [glow] = self.index.find("Glow")
        self.assertTrue(glow.anonymous)
        self.assertEqual([c.short for c in self.index.types()],
                         ["DeskLamp", "Lamp", "Glow"])

    def test_search_reads_the_database(self) -> None:
        hits = self.index.search("Lamp")
        self.assertEqual(hits[0]["name"], "Lamp")
        prose = self.index.search("lasts milliseconds")
        self.assertEqual([hit["name"] for hit in prose], ["Lamp::glow"])


if __name__ == "__main__":
    unittest.main()

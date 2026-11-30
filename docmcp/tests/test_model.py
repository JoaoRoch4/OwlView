"""Doxygen's XML read into classes and members, and searched."""

from __future__ import annotations

import unittest
from pathlib import Path

from docmcp import model

XML = Path(__file__).parent / "fixtures" / "xml"


class ModelTest(unittest.TestCase):
    def setUp(self) -> None:
        self.index = model.Index(XML)

    def test_compounds_and_names(self) -> None:
        self.assertEqual(sorted(c.name for c in self.index.compounds),
                         ["Lamp", "room::DeskLamp"])
        # The short name finds what lives in a namespace.
        [desk] = self.index.find("DeskLamp")
        self.assertEqual(desk.name, "room::DeskLamp")

    def test_text_keeps_code_and_lists(self) -> None:
        [lamp] = self.index.find("Lamp")
        self.assertEqual(lamp.brief,
                         "The light over a picture, kept in "
                         "`lamp/<id>.json`.")
        # The comment's own line break is a space; the list stays a list.
        self.assertIn("One per window. It fades:", lamp.detail)
        self.assertIn("- in, over 200 ms;", lamp.detail)
        self.assertEqual((lamp.file, lamp.line), ("src/lamp.h", 15))

    def test_members(self) -> None:
        [lamp] = self.index.find("Lamp")
        kinds = {(m.name, m.kind, m.section) for m in lamp.members}
        self.assertIn(("level", "property", "property"), kinds)
        self.assertIn(("levelChanged", "signal", "signal"), kinds)
        prop = next(m for m in lamp.members if m.kind == "property")
        self.assertEqual(prop.signature, "Q_PROPERTY int level")
        self.assertTrue(prop.documented)
        paint = next(m for m in lamp.members if m.name == "paint")
        self.assertTrue(paint.virtual)
        self.assertEqual(paint.signature, "void Lamp::paint() override")

    def test_search_names_first_then_prose(self) -> None:
        hits = self.index.search("Lamp")
        self.assertEqual(hits[0]["name"], "Lamp")
        # `using Lamp::Lamp` in DeskLamp is not a hit of its own.
        self.assertNotIn("room::DeskLamp::Lamp",
                         [hit["name"] for hit in hits])
        prose = self.index.search("bright 100")
        self.assertEqual(prose[0]["name"], "Lamp::level")
        self.assertEqual(self.index.search("glow", kind="property"), [])

    def test_tree(self) -> None:
        tree = self.index.tree("DeskLamp", 2)
        self.assertEqual(tree["bases"],
                         [{"name": "Lamp", "bases": [
                             {"name": "QtObj", "bases": []}]}])
        down = self.index.tree("Lamp", 1)
        self.assertEqual(down["derived"], [{"name": "DeskLamp"}])

    def test_diagram_lines(self) -> None:
        page = XML.parent / "diagram.md"
        page.write_text("## Lights\n\n```mermaid\nclassDiagram\n"
                        "    QtObj <|-- Lamp\n    Lamp <|-- Lampshade\n"
                        "```\n", "utf-8")
        try:
            self.assertEqual(model.diagram_of("Lamp", page),
                             ["Lights: QtObj <|-- Lamp",
                              "Lights: Lamp <|-- Lampshade"])
            self.assertEqual(model.diagram_of("Lampshade", page),
                             ["Lights: Lamp <|-- Lampshade"])
        finally:
            page.unlink()


if __name__ == "__main__":
    unittest.main()

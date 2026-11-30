"""The QML components, read by hand."""

from __future__ import annotations

import unittest
from pathlib import Path

from docmcp import qml

DIMMER = Path(__file__).parent / "fixtures" / "qml" / "Dimmer.qml"


class QmlTest(unittest.TestCase):
    def setUp(self) -> None:
        self.dimmer = qml.parse(DIMMER, "Lights")

    def test_root_and_header(self) -> None:
        self.assertEqual(self.dimmer.base, "Item")
        self.assertEqual(self.dimmer.comment,
                         "A dimmer for the lamp. It shows the level.")
        self.assertEqual(self.dimmer.pragmas, ["ComponentBehavior: Bound"])
        self.assertEqual(self.dimmer.summary()["about"],
                         "A dimmer for the lamp.")

    def test_members_and_their_comments(self) -> None:
        found = {m.name: m for m in self.dimmer.members}
        # Only the root object's declarations: not the inner Rectangle's.
        self.assertEqual(sorted(found), ["Knob", "Mode", "amount", "dark",
                                         "knob", "label", "lamp",
                                         "released"])
        self.assertEqual(found["lamp"].signature,
                         "required property QtObject lamp")
        self.assertEqual(found["lamp"].comment, "The lamp it dims.")
        self.assertEqual(found["amount"].signature,
                         "property real amount: 0.5")
        self.assertEqual(found["dark"].comment, "")
        self.assertEqual(found["released"].signature,
                         "signal released(int level)")
        self.assertEqual(found["label"].signature,
                         "function label(level : int) : string")
        self.assertEqual(found["label"].comment, 'The level as text ("50 %").')
        self.assertEqual(found["Knob"].signature,
                         "component Knob: Rectangle")
        self.assertEqual(found["Mode"].kind, "enum")

    def test_braces_in_strings_do_not_count(self) -> None:
        self.assertEqual(qml.code_of('x: "{a}" // }'), 'x: ""')

    def test_the_real_modules(self) -> None:
        found = qml.modules()
        self.assertTrue({"MediaPlayer", "MediaControls", "Config"}
                        <= set(found))
        seek = qml.find("MediaControls.PlaybackSeekControl")
        self.assertEqual(seek.base, "Item")
        self.assertTrue(any(m.name == "previewRequested"
                            for m in seek.members))
        with self.assertRaisesRegex(qml.DocError, "close: "):
            qml.find("PlaybackSeek")


if __name__ == "__main__":
    unittest.main()

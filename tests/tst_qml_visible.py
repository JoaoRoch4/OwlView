#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""A component's own rule for being seen isn't lost where it is used.

In QML a property written where a component is used takes the place of the
component's own binding; it adds nothing to it. The player's controls hid
themselves over a picture, and the `visible: !root.pip` of UiMain brought them
back there (the user, 2026-12-25: "Conserta o bug do play aparecendo nas fotos
que voltou"). So whoever writes the `visible` of a component that has a rule of
its own repeats that rule's names; or, better, the component takes one more
reason and nobody writes it.

    tst_qml_visible.py [<path to the QML folder>...]
"""

from __future__ import annotations

import re
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FOLDERS = [Path(each) for each in sys.argv[1:]] or [ROOT / "qml", ROOT / "src" / "presentation"]
del sys.argv[1:]

OPENS = re.compile(r"^( *)(?:[a-z]\w*: )?([A-Z]\w*) \{$")
# No rule: a component that starts hidden or shown, for its user to say.
CONSTANT = re.compile(r"true|false")


def visible_of(lines: list[str], start: int, indent: int) -> tuple[int, str] | None:
    """The line and the binding of the object opened at start, whole."""
    deeper = " " * (indent + 4)
    for at in range(start + 1, len(lines)):
        line = lines[at]
        if line.startswith(" " * indent + "}"):
            return None
        if not line.startswith(deeper + "visible: "):
            continue
        binding = line.strip().removeprefix("visible: ")
        for more in lines[at + 1:]:
            if not more.startswith(deeper + " "):
                break
            binding += " " + more.strip()
        return at, binding
    return None


def names(binding: str) -> set[str]:
    """What a binding asks about: `!root.showingImage` asks showingImage."""
    bare = re.sub(r'"[^"]*"', "", binding)
    return {path.split(".")[-1] for path in re.findall(r"[a-zA-Z_][\w.]*", bare)}


def lost_rules(files: list[Path]) -> list[str]:
    texts = {file: file.read_text().split("\n") for file in files}
    rules: dict[str, str] = {}
    for file, lines in texts.items():
        for at, line in enumerate(lines):
            opened = OPENS.match(line)
            if opened and opened[1] == "":  # The file's own root.
                own = visible_of(lines, at, 0)
                if own and not CONSTANT.fullmatch(own[1]):
                    rules[file.stem] = own[1]
                break
    lost: list[str] = []
    for file, lines in texts.items():
        for at, line in enumerate(lines):
            opened = OPENS.match(line)
            if not opened or opened[2] not in rules or opened[1] == "":
                continue
            used = visible_of(lines, at, len(opened[1]))
            if used and not names(rules[opened[2]]) <= names(used[1]):
                lost.append(f"{file}:{used[0] + 1}: visible: {used[1]} takes the place of "
                            f"{opened[2]}'s own, {rules[opened[2]]}")
    return lost


class QmlVisible(unittest.TestCase):
    def test_no_rule_is_lost(self) -> None:
        files = sorted(file for folder in FOLDERS for file in folder.rglob("*.qml"))
        self.assertGreater(len(files), 100)
        self.assertEqual([], lost_rules(files))

    def test_it_sees_a_lost_one(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            controls = Path(folder) / "Controls.qml"
            controls.write_text("import QtQuick\n\nItem {\n    id: root\n\n"
                                "    visible: !root.showingImage\n        && !root.covered\n}\n")
            user = Path(folder) / "Main.qml"

            def lost_with(line: str) -> list[str]:
                user.write_text("import QtQuick\n\nItem {\n    Controls {\n        id: controls\n\n"
                                f"        {line}\n    }}\n}}\n")
                return lost_rules([controls, user])

            self.assertEqual(1, len(lost_with("visible: !root.pip")))
            self.assertEqual([], lost_with("alone: root.pip"))
            self.assertEqual([], lost_with("visible: !showingImage && !covered && !root.pip"))


if __name__ == "__main__":
    unittest.main()

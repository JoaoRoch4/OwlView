"""The CLAUDE.md's documentation rules."""

from __future__ import annotations

import unittest
from pathlib import Path

from docmcp import lint, model

XML = Path(__file__).parent / "fixtures" / "xml"

HEADER = """\
#pragma once

// A loose file comment: fine, nothing follows it directly.

/**
 * The light. Kept in `lamp/<id>.json`, its colour like `#ffcc00`.
 * Raw: <site> and #121212, but <b>bold</b> is HTML.
 */
class Lamp : public QtObj {
 public:
  // The level, 0 to 100.
  int level() const;

  /** Glows for ms. */
  void glow(int ms) {
    // Inside a body: fine.
    int x = ms;
  }
};

/** Writes `app-<date>.log` in the logs folder. */
void writeLog();
"""


class LintTest(unittest.TestCase):
    def test_html_outside_backticks(self) -> None:
        found = lint.check_html("src/lamp.h", HEADER)
        messages = [f.message for f in found]
        self.assertEqual(len(found), 2, messages)
        self.assertIn("'<site>'", messages[0])
        self.assertIn("'#121212'", messages[1])
        self.assertTrue(all(f.line == 7 for f in found))

    def test_first_sentence(self) -> None:
        found = lint.check_first_sentence("src/lamp.h", HEADER)
        self.assertEqual([(f.line, f.check) for f in found],
                         [(21, "first-sentence")])
        self.assertEqual(lint.first_sentence("The light. Kept in x."),
                         "The light.")

    def test_line_comment_above_a_declaration(self) -> None:
        found = lint.check_line_comments("src/lamp.h", HEADER)
        self.assertEqual([f.line for f in found], [11])

    def test_line_comment_above_a_static_assert_is_fine(self) -> None:
        # Doxygen documents no static_assert: a `//` above one stays.
        text = ("// Made by main() only.\n"
                "static_assert(!std::is_default_constructible_v<Lamp>);\n")
        self.assertEqual(lint.check_line_comments("src/lamp.h", text), [])

    def test_undocumented_leaves_accessors_and_overrides(self) -> None:
        index = model.Index(XML)
        found = lint.check_undocumented(index, {"src/lamp.h",
                                                "src/desklamp.h"})
        # level() and levelChanged() are the property's; paint() overrides;
        # level_ is private; DeskLamp's `using Lamp::Lamp` is inherited.
        self.assertEqual([f.message for f in found],
                         ["function Lamp::glow"])


if __name__ == "__main__":
    unittest.main()

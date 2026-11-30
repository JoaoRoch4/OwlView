"""The skills' tables of known failures, parsed and matched."""

from __future__ import annotations

import unittest

from buildmcp import knowledge

TABLE = """\
# A skill

| Symptom (log or annotation) | Cause | Fix |
|---|---|---|
| `No space left on device` | a cold build filled the runner | free disk |
| qmllint red (`gh run view <id> --log \\| grep "to fix"`) | a QML finding | fix the QML |
| `'this' argument … has type 'const UiHarness'` | a const helper | drop the const |

| Workflow | Starts on |
|---|---|
| `tests.yml` | push |
"""


class KnowledgeTest(unittest.TestCase):
    def test_only_failure_tables_are_read(self) -> None:
        issues = knowledge.parse_tables("demo", TABLE)
        self.assertEqual(len(issues), 3)
        self.assertEqual(issues[0].fix, "free disk")

    def test_escaped_pipe_stays_in_the_cell(self) -> None:
        issues = knowledge.parse_tables("demo", TABLE)
        self.assertIn("--log | grep", issues[1].symptom)
        self.assertEqual(issues[1].cause, "a QML finding")

    def test_code_span_matches_a_log(self) -> None:
        issues = knowledge.parse_tables("demo", TABLE)
        found = knowledge.diagnose(
            "2026 ##[error]No space left on device", issues)
        self.assertEqual(found[0].issue.fix, "free disk")

    def test_ellipsis_needs_every_piece(self) -> None:
        issues = knowledge.parse_tables("demo", TABLE)
        log = ("error: 'this' argument to member function 'view' has type "
               "'const UiHarness', but function is not marked const")
        self.assertEqual(knowledge.diagnose(log, issues)[0].issue.fix,
                         "drop the const")
        self.assertEqual(knowledge.diagnose("'this' argument", issues), [])

    def test_strength_tells_log_text_from_words(self) -> None:
        issues = knowledge.parse_tables("demo", TABLE)
        [found] = knowledge.diagnose("No space left on device", issues)
        self.assertEqual(found.strength, "log text")
        weak = knowledge.diagnose("a const helper argument UiHarness type",
                                  issues)
        self.assertEqual(weak[0].strength, "words only")

    def test_unrelated_text_matches_nothing(self) -> None:
        issues = knowledge.parse_tables("demo", TABLE)
        self.assertEqual(knowledge.diagnose("all green", issues), [])

    def test_the_real_skills_have_tables(self) -> None:
        skills = {issue.skill for issue in knowledge.known_issues()}
        self.assertTrue({"cloud-builds", "cloud-tests",
                         "build-optimization"} <= skills)


if __name__ == "__main__":
    unittest.main()

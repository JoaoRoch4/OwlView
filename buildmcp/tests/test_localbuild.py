"""buildApk's options, checked by buildApk's own parser."""

from __future__ import annotations

import unittest

from buildmcp import localbuild
from buildmcp.repo import BuildError


class LocalBuildTest(unittest.TestCase):
    def test_valid_flags_name_their_presets(self) -> None:
        self.assertEqual(localbuild.validate("x"), ["android-max"])
        self.assertEqual(localbuild.validate("-Ag"),
                         ["android-ci-max", "android-ci-debug",
                          "android-ci-relwithdebinfo"])

    def test_buildapk_refusals_come_through(self) -> None:
        with self.assertRaisesRegex(BuildError, "free-memory"):
            localbuild.validate("gM")

    def test_refused_letters(self) -> None:
        for flags in ("xl", "T", "p", "xB", "K", "xP"):
            with self.assertRaisesRegex(BuildError, "not through this tool"):
                localbuild.validate(flags)

    def test_shape(self) -> None:
        with self.assertRaisesRegex(BuildError, "letters"):
            localbuild.validate("x; rm -rf /")
        self.assertEqual(localbuild.validate("xj2"), ["android-max"])

    def test_cloud_runs_are_not_heavy(self) -> None:
        self.assertFalse(localbuild.is_heavy("Ag"))
        self.assertTrue(localbuild.is_heavy("xj2"))

    def test_free_memory_needs_the_user(self) -> None:
        with self.assertRaisesRegex(BuildError, "ask the user"):
            localbuild.start("xM", None, confirm_free_memory=False,
                             ignore_heat=False)


if __name__ == "__main__":
    unittest.main()

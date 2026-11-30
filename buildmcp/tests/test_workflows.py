"""The workflows' filters and concurrency groups, as GitHub reads them."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from buildmcp import workflows

APK = """\
name: Build APK
run-name: x
on:
  workflow_dispatch:
    inputs:
      variant:
        type: choice
        options: [release, debug, relDbg]
  push:
    branches: [main]
    paths:
      - 'src/**'
      - 'CMakeLists.txt'
concurrency:
  group: build-apk-${{ github.ref }}-${{ inputs.variant || 'release' }}
  cancel-in-progress: true
jobs: {}
"""

X11 = """\
name: X11
on:
  push:
    paths: ['MediaPlayer/**']
concurrency:
  group: x11-${{ github.ref }}
jobs: {}
"""

MANUAL = """\
name: Tidy
on: workflow_dispatch
jobs: {}
"""


class WorkflowsTest(unittest.TestCase):
    def setUp(self) -> None:
        self.dir = tempfile.TemporaryDirectory()
        folder = Path(self.dir.name)
        (folder / "build-apk.yml").write_text(APK)
        (folder / "x11.yml").write_text(X11)
        (folder / "tidy.yml").write_text(MANUAL)
        self.apk = workflows.by_file("build-apk", folder)
        self.x11 = workflows.by_file("x11.yml", folder)
        self.tidy = workflows.by_file("tidy", folder)

    def tearDown(self) -> None:
        self.dir.cleanup()

    def test_glob(self) -> None:
        self.assertTrue(workflows.glob_match("src/**", "src/a/b.cpp"))
        self.assertFalse(workflows.glob_match("src/*", "src/a/b.cpp"))
        self.assertTrue(workflows.glob_match("CMakeLists.txt",
                                             "CMakeLists.txt"))
        self.assertFalse(workflows.glob_match("CMakeLists.txt",
                                              "tests/CMakeLists.txt"))

    def test_on_key_read_as_true_by_yaml(self) -> None:
        self.assertEqual(self.apk.push_branches, ["main"])
        self.assertIn("variant", self.apk.inputs)

    def test_push_filters(self) -> None:
        files = ["src/main.cpp", "buildmcp/server.py"]
        self.assertEqual(self.apk.pushed_by("main", files), ["src/main.cpp"])
        self.assertEqual(self.apk.pushed_by("feature", files), [])
        # No branch filter: any branch.
        self.assertEqual(self.x11.pushed_by("feature",
                                            ["MediaPlayer/Main.qml"]),
                         ["MediaPlayer/Main.qml"])
        self.assertEqual(self.tidy.pushed_by("main", files), [])

    def test_groups(self) -> None:
        self.assertEqual(self.apk.group_for("main"),
                         "build-apk-refs/heads/main-release")
        self.assertEqual(self.apk.group_for("main", "debug"),
                         "build-apk-refs/heads/main-debug")
        self.assertEqual(self.x11.group_for("main"), "x11-refs/heads/main")
        self.assertIsNone(self.tidy.group_for("main"))

    def test_variant_of_title(self) -> None:
        self.assertEqual(workflows.variant_of_title("Build APK (debug)"),
                         "debug")
        self.assertEqual(workflows.variant_of_title("0.0.7: LLVM 22"),
                         "release")

    def test_the_real_workflows_parse(self) -> None:
        names = {workflow.file for workflow in workflows.load()}
        self.assertTrue({"build-apk.yml", "tests.yml", "x11.yml"} <= names)


if __name__ == "__main__":
    unittest.main()

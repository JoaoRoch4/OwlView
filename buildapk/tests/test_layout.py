"""Every build dir in build/, and ready-apk/ (2026-12-03)."""

from __future__ import annotations

import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from buildapk import readyapk
from buildapk.layout import BuildLayout
from buildapk.readyapk import ReadyApk
from buildapk.targets import (
    APK, APK_DEBUG, APK_MAX, APK_RELDEBUG, CLOUD, PC_APK, TERMUX, TERMUX_MAX,
    TERMUX_PREVIEW, Target,
)

ROOT = Path(__file__).resolve().parents[2]


class PresetsTest(unittest.TestCase):
    """CMakePresets.json's build dirs are the targets', all in build/."""

    def test_every_binary_dir_in_build(self) -> None:
        presets = json.loads((ROOT / "CMakePresets.json").read_text(
            encoding="utf-8"))
        for preset in presets["configurePresets"]:
            binary = preset.get("binaryDir")
            if binary is None:
                continue
            with self.subTest(preset=preset["name"]):
                self.assertRegex(binary, r"^\$\{sourceDir\}/build/build-")
            for value in preset.get("cacheVariables", {}).values():
                if isinstance(value, str) and "thinlto-cache-dir" in value:
                    self.assertIn("${sourceDir}/build/build-", value)

    def test_targets_match_presets(self) -> None:
        presets = {preset["name"]: preset for preset in json.loads(
            (ROOT / "CMakePresets.json").read_text(encoding="utf-8"))
            ["configurePresets"]}
        for target in (APK, APK_MAX, APK_DEBUG, APK_RELDEBUG, TERMUX,
                       TERMUX_MAX, TERMUX_PREVIEW, PC_APK):
            with self.subTest(preset=target.preset):
                self.assertEqual(
                    presets[target.preset]["binaryDir"],
                    "${sourceDir}/" + target.build_dir.as_posix())
        self.assertEqual(APK.build_dir, Path("build/build-no-op"))
        self.assertEqual(CLOUD.build_dir, Path("build/build-cloud"))


class LayoutTest(unittest.TestCase):
    """The old layout moves into build/ once, CMake's cache left behind."""

    def setUp(self) -> None:
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)

    def tearDown(self) -> None:
        self.folder.cleanup()

    def make(self, *names: str) -> None:
        for name in names:
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("x")

    def test_old_layout_moves(self) -> None:
        self.make("build/CMakeCache.txt", "build/build.ninja",
                  "build/CMakeFiles/x.cmake", "build/unitybuild/blocks.tsv",
                  "build-max/CMakeCache.txt", "build-max/thinlto-cache/a",
                  "build-termux/MediaPlayerApp", "src/a.cpp")
        (self.root / ".qmlls.ini").write_text(
            "[General]\nbuildDir=\"build:build/Config:build/MediaControls\"\n")
        os.symlink("build-max/compile_commands.json",
                   self.root / "compile_commands.json")
        moved = BuildLayout(self.root).migrate()
        self.assertEqual(len(moved), 3)
        build = self.root / "build"
        self.assertEqual(sorted(path.name for path in build.iterdir()),
                         ["build-max", "build-no-op", "build-termux"])
        # The unity blocks and the caches stay; CMake's own go.
        self.assertTrue((build / "build-no-op/unitybuild/blocks.tsv").exists())
        self.assertTrue((build / "build-no-op/build.ninja").exists())
        self.assertFalse((build / "build-no-op/CMakeCache.txt").exists())
        self.assertFalse((build / "build-no-op/CMakeFiles").exists())
        self.assertTrue((build / "build-max/thinlto-cache/a").exists())
        self.assertFalse((build / "build-max/CMakeCache.txt").exists())
        self.assertTrue((build / "build-termux/MediaPlayerApp").exists())
        self.assertFalse((self.root / "build-max").exists())
        self.assertTrue((self.root / "src/a.cpp").exists())
        self.assertEqual(
            (self.root / ".qmlls.ini").read_text(),
            "[General]\nbuildDir=\"build/build-no-op:"
            "build/build-no-op/Config:build/build-no-op/MediaControls\"\n")
        self.assertEqual(os.readlink(self.root / "compile_commands.json"),
                         "build/build-max/compile_commands.json")
        # Once only.
        self.assertEqual(BuildLayout(self.root).migrate(), [])

    def test_new_layout_untouched(self) -> None:
        self.make("build/build-no-op/CMakeCache.txt",
                  "build/build-max/CMakeCache.txt")
        self.assertEqual(BuildLayout(self.root).migrate(), [])
        self.assertTrue(
            (self.root / "build/build-no-op/CMakeCache.txt").exists())

    def test_a_dir_already_moved_stays(self) -> None:
        self.make("build/build-max/CMakeCache.txt", "build-max/CMakeCache.txt")
        with mock.patch("builtins.print"):
            self.assertEqual(BuildLayout(self.root).migrate(), [])
        self.assertTrue((self.root / "build-max/CMakeCache.txt").exists())
        self.assertTrue(
            (self.root / "build/build-max/CMakeCache.txt").exists())


class ReadyApkTest(unittest.TestCase):
    """Every signed APK copied to ready-apk/<package>-<version>.apk."""

    def test_copy_named_by_package_and_version(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            cwd = os.getcwd()
            os.chdir(folder)
            try:
                Path("VERSION").write_text("0.0.12\n")
                for target, version in ((APK, None), (APK_DEBUG, None),
                                        (CLOUD, "0.0.10")):
                    signed = target.signed_apk
                    signed.parent.mkdir(parents=True)
                    signed.write_bytes(target.preset.encode())
                    if version:
                        (target.build_dir / "VERSION").write_text(version)
                    with mock.patch("builtins.print"):
                        ReadyApk(target).keep()
                ready = sorted(path.name
                               for path in readyapk.READY.iterdir())
                self.assertEqual(ready, [
                    "com.rocha.owlview-0.0.10.apk",
                    "com.rocha.owlview-0.0.12.apk",
                    "com.rocha.owlview.debug-0.0.12.apk"])
                self.assertEqual(
                    (readyapk.READY / "com.rocha.owlview-0.0.10.apk")
                    .read_bytes(), b"android-ci-max")
            finally:
                os.chdir(cwd)

    def test_reldebug_name(self) -> None:
        target: Target = APK_RELDEBUG
        with mock.patch.object(ReadyApk, "version", return_value="1.2.3"):
            self.assertEqual(ReadyApk(target).path,
                             Path("ready-apk/com.rocha.owlview.reldebug-"
                                  "1.2.3.apk"))


if __name__ == "__main__":
    unittest.main()

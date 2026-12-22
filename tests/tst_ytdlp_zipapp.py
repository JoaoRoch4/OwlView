#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""cmake/ytdlp_zipapp.py: yt-dlp from its git repository, its zipapp made by
yt-dlp's own Makefile (the user, 2026-12-20: "Faz o maestro compilar o
gallerydl e ytpdl com o make"), then written again for speed (bytecode,
stored). Offline: a local repository stands for GitHub, with a Makefile
that makes a zipapp the way yt-dlp's does (make yt-dlp-extra).

    tst_ytdlp_zipapp.py <path to cmake/ytdlp_zipapp.py>
"""

from __future__ import annotations

import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

SCRIPT = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else Path(
    __file__).resolve().parents[1] / "cmake" / "ytdlp_zipapp.py"

# yt-dlp's two targets, as small as they get: the lazy extractors file and
# the zipapp (a #! line, then the zip).
MAKEFILE = """\
lazy-extractors:
\techo 'LAZY = True' > yt_dlp/extractor/lazy_extractors.py
yt-dlp-extra:
\trm -rf zip && mkdir -p zip/yt_dlp/extractor
\tcp yt_dlp/*.py zip/yt_dlp/ && cp yt_dlp/extractor/*.py zip/yt_dlp/extractor/
\trm zip/yt_dlp/__main__.py && cp yt_dlp/__main__.py zip/
\t(cd zip && zip -q -r ../yt-dlp.zip .)
\techo '#!$(PYTHON)' > yt-dlp && cat yt-dlp.zip >> yt-dlp && rm yt-dlp.zip
\trm -rf zip
"""


def git(*args: str, cwd: Path) -> str:
    return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t",
                           *args], cwd=cwd, check=True, text=True,
                          capture_output=True).stdout.strip()


@unittest.skipUnless(shutil.which("make") and shutil.which("zip"),
                     "needs make and zip")
class TestYtDlpZipapp(unittest.TestCase):
    def setUp(self) -> None:
        self.dir = tempfile.TemporaryDirectory()
        root = Path(self.dir.name)
        self.repo = root / "repo"
        package = self.repo / "yt_dlp"
        (package / "extractor").mkdir(parents=True)
        (package / "__init__.py").write_text("from .version import __version__\n")
        (package / "__main__.py").write_text(
            "import yt_dlp\nprint(yt_dlp.__version__)\n")
        (package / "version.py").write_text("__version__ = '2026.12.01'\n")
        (package / "extractor" / "__init__.py").write_text("")
        (self.repo / "Makefile").write_text(MAKEFILE)
        git("init", "-q", "-b", "master", cwd=self.repo)
        git("add", "-A", cwd=self.repo)
        git("commit", "-q", "-m", "one", cwd=self.repo)
        self.work = root / "work"
        self.out = root / "raw" / "ytdlp"

    def tearDown(self) -> None:
        self.dir.cleanup()

    def build(self, repo: Path | None = None) -> str:
        run = subprocess.run(
            [sys.executable, str(SCRIPT), "--repo", str(repo or self.repo),
             "--ref", "master", "--work", str(self.work), "--out", str(self.out)],
            text=True, capture_output=True, timeout=300)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        return run.stdout

    def run_zipapp(self) -> str:
        return subprocess.run([sys.executable, str(self.out)], check=True,
                              text=True, capture_output=True).stdout.strip()

    def test_the_makefiles_zipapp_runs(self) -> None:
        self.assertIn("2026.12.01", self.build())
        self.assertEqual(self.run_zipapp(), "2026.12.01")
        names = zipfile.ZipFile(self.out).namelist()
        # Made by the Makefile: lazy_extractors.py, __main__.py at the top.
        for name in ("__main__.py", "yt_dlp/__init__.py",
                     "yt_dlp/extractor/lazy_extractors.py"):
            self.assertIn(name, names)
        self.assertNotIn("yt_dlp/__main__.py", names)

    def test_written_again_for_speed(self) -> None:
        self.build()
        zf = zipfile.ZipFile(self.out)
        for info in zf.infolist():
            self.assertEqual(info.compress_type, zipfile.ZIP_STORED, info.filename)
        self.assertIn("yt_dlp/version.pyc", zf.namelist())
        self.assertTrue(self.out.read_bytes().startswith(b"#!/usr/bin/env python3\n"))

    def test_the_same_commit_is_not_built_again(self) -> None:
        self.build()
        before = self.out.stat().st_mtime_ns
        self.assertIn("already built", self.build())
        self.assertEqual(self.out.stat().st_mtime_ns, before)

    def test_a_broken_makefile_keeps_the_last_one(self) -> None:
        self.build()
        before = self.out.read_bytes()
        (self.repo / "Makefile").write_text("yt-dlp-extra:\n\tfalse\n")
        git("commit", "-q", "-am", "broken", cwd=self.repo)
        self.assertIn("the last yt-dlp stays", self.build())
        self.assertEqual(self.out.read_bytes(), before)

    def test_unreachable_the_last_one_stays(self) -> None:
        self.build()
        before = self.out.read_bytes()
        self.assertIn("stays", self.build(repo=Path(self.dir.name) / "nowhere"))
        self.assertEqual(self.out.read_bytes(), before)


class TestWhereTheApkFindsIt(unittest.TestCase):
    """androiddeployqt deletes from each folder android/ and Qt's template
    share with android-build/ whatever those lack: yt-dlp, in
    android-build/res/raw, was gone before Gradle ran, and the APK of
    0.1.78 had youtubedl-android's 2025.11.12 (2026-12-22)."""

    ROOT = Path(__file__).resolve().parents[1]
    TEMPLATE = {"res", "libs", "src", "assets", "gradle"}

    def test_in_a_folder_androiddeployqt_never_cleans(self) -> None:
        cmake = (self.ROOT / "CMakeLists.txt").read_text()
        gradle = (self.ROOT / "android" / "build.gradle.kts").read_text()
        cleaned = self.TEMPLATE | {
            p.name for p in (self.ROOT / "android").iterdir() if p.is_dir()}
        for name, source_set in (("ytdlp_zip", "res"),
                                 ("gallerydl_zip", "assets")):
            with self.subTest(name):
                found = re.search(
                    rf'set\({name} "\$\{{CMAKE_BINARY_DIR\}}/android-build/([^/"]+)/',
                    cmake)
                assert found is not None
                folder = found.group(1)
                self.assertNotIn(folder, cleaned)
                self.assertRegex(
                    gradle, rf'(?m)^\s*{source_set}\.only\(.*"{folder}"')


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], "-v"])

#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""cmake/gallerydl_zipapp.py: gallery-dl from its git repository, built into
the APK's gallerydl.zip with its pinned dependencies (the user, 2026-12-14:
"Baixe o repo do gallerydl e coloque um binario compilado no apk igual
ytpdl"), its dependencies from their own repositories at the pins' tags
(2026-12-20: "O gallerydl do gh"). Offline: local repositories stand for
GitHub and a folder of wheels for PyPI (pip --no-index --find-links), which
only the fallback uses.

    tst_gallerydl_zipapp.py <path to cmake/gallerydl_zipapp.py>
"""

from __future__ import annotations

import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

SCRIPT = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else Path(
    __file__).resolve().parents[1] / "cmake" / "gallerydl_zipapp.py"


def git(*args: str, cwd: Path) -> str:
    return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t",
                           *args], cwd=cwd, check=True, text=True,
                          capture_output=True).stdout.strip()


def wheel(folder: Path, name: str, version: str, files: dict[str, str]) -> None:
    """A pure-Python wheel pip --find-links takes."""
    module = name.replace("-", "_")
    info = f"{module}-{version}.dist-info"
    path = folder / f"{module}-{version}-py3-none-any.whl"
    with zipfile.ZipFile(path, "w") as whl:
        for file, text in files.items():
            whl.writestr(file, text)
        whl.writestr(f"{info}/METADATA",
                     f"Metadata-Version: 2.1\nName: {name}\nVersion: {version}\n")
        whl.writestr(f"{info}/WHEEL",
                     "Wheel-Version: 1.0\nGenerator: test\nRoot-Is-Purelib: true\n"
                     "Tag: py3-none-any\n")
        whl.writestr(f"{info}/RECORD", "")


def tagged_repo(path: Path, tag: str, files: dict[str, str]) -> None:
    """A repository with files, its one commit tagged."""
    for file, text in files.items():
        (path / file).parent.mkdir(parents=True, exist_ok=True)
        (path / file).write_text(text)
    git("init", "-q", "-b", "main", cwd=path)
    git("add", "-A", cwd=path)
    git("commit", "-q", "-m", "release", cwd=path)
    git("tag", tag, cwd=path)


class TestGalleryDlZipapp(unittest.TestCase):
    def setUp(self) -> None:
        self.dir = tempfile.TemporaryDirectory()
        root = Path(self.dir.name)
        # The repository, as gallery-dl's: the package and what is not it.
        self.repo = root / "repo"
        package = self.repo / "gallery_dl"
        (package / "extractor").mkdir(parents=True)
        (package / "__init__.py").write_text("from . import version\n")
        (package / "__main__.py").write_text("print('gallery-dl main')\n")
        (package / "version.py").write_text('__version__ = "1.40.0-dev"\n')
        (package / "extractor" / "__init__.py").write_text("")
        (package / "extractor" / "rule34.py").write_text("NAME = 'rule34'\n")
        (self.repo / "test").mkdir()
        (self.repo / "test" / "test_results.py").write_text("x = 1\n")
        (self.repo / "setup.py").write_text("")
        git("init", "-q", "-b", "master", cwd=self.repo)
        git("add", "-A", cwd=self.repo)
        git("commit", "-q", "-m", "one", cwd=self.repo)
        # GitHub's repositories of the dependencies, as theirs are laid out:
        # requests under src/ with a v tag, urllib3 under src/ without its
        # generated _version.py.
        self.dep_repos = root / "deps"
        tagged_repo(self.dep_repos / "requests", "v2.34.2", {
            "src/requests/__init__.py": "NAME = 'requests'\n",
            "src/requests/py.typed": "",
            "tests/test_requests.py": "x = 1\n"})
        tagged_repo(self.dep_repos / "urllib3", "2.8.0", {
            "src/urllib3/__init__.py": "from ._version import __version__\n",
            "src/urllib3/util/__init__.py": "",
            "src/urllib3/tests/test_x.py": "x = 1\n"})
        # PyPI: the dependencies, and the pinned gallery-dl for offline.
        self.wheels = root / "wheels"
        self.wheels.mkdir()
        wheel(self.wheels, "requests", "2.34.2",
              {"requests/__init__.py": "NAME = 'requests'\n"})
        wheel(self.wheels, "urllib3", "2.8.0",
              {"urllib3/__init__.py": "__version__ = '2.8.0'\n"})
        wheel(self.wheels, "gallery-dl", "1.32.21",
              {"gallery_dl/__init__.py": "from . import version\n",
               "gallery_dl/version.py": '__version__ = "1.32.21"\n'})
        self.requirements = root / "requirements.txt"
        self.requirements.write_text(
            "# test\ngallery-dl==1.32.21\nrequests==2.34.2\nurllib3==2.8.0\n")
        self.work = root / "work"
        self.out = root / "assets" / "gallerydl.zip"

    def tearDown(self) -> None:
        self.dir.cleanup()

    def build(self, repo: Path | None = None) -> str:
        run = subprocess.run(
            [sys.executable, str(SCRIPT), "--repo", str(repo or self.repo),
             "--ref", "master", "--requirements", str(self.requirements),
             "--work", str(self.work), "--out", str(self.out),
             "--find-links", str(self.wheels),
             "--dep-repos", str(self.dep_repos)],
            text=True, capture_output=True, timeout=300)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        return run.stdout

    def version_in_zip(self) -> str:
        code = ("import sys; sys.path.insert(0, sys.argv[1]); "
                "import gallery_dl, requests, urllib3; "
                "print(gallery_dl.version.__version__, requests.NAME, "
                "urllib3.__version__)")
        return subprocess.run([sys.executable, "-c", code, str(self.out)],
                              check=True, text=True,
                              capture_output=True).stdout.strip()

    def test_the_repository_and_its_dependencies_go_in(self) -> None:
        self.build()
        names = zipfile.ZipFile(self.out).namelist()
        for name in ("gallery_dl/__init__.py", "gallery_dl/__main__.py",
                     "gallery_dl/extractor/rule34.py", "requests/__init__.py"):
            self.assertIn(name, names)
        self.assertFalse(any(n.startswith(("test/", "setup.py")) for n in names))
        self.assertEqual(self.version_in_zip(), "1.40.0-dev requests 2.8.0")

    def test_the_dependencies_come_from_their_tags(self) -> None:
        self.build()
        names = zipfile.ZipFile(self.out).namelist()
        # The package's files, as its wheel has them; no tests, no src/.
        for name in ("requests/__init__.py", "requests/py.typed",
                     "urllib3/__init__.py", "urllib3/util/__init__.py",
                     "urllib3/_version.py"):
            self.assertIn(name, names)
        self.assertFalse(any("tests/" in n or n.startswith("src/")
                             for n in names), names)

    def test_a_dependency_without_its_tag_keeps_the_last_zip(self) -> None:
        self.build()
        before = self.out.read_bytes()
        self.requirements.write_text(
            "gallery-dl==1.32.21\nrequests==2.99.0\nurllib3==2.8.0\n")
        self.assertIn("the last one stays", self.build())
        self.assertEqual(self.out.read_bytes(), before)

    def test_the_zip_is_stored_for_speed(self) -> None:
        self.build()
        for info in zipfile.ZipFile(self.out).infolist():
            self.assertEqual(info.compress_type, zipfile.ZIP_STORED, info.filename)

    def test_the_same_commit_is_not_built_again(self) -> None:
        self.build()
        before = self.out.stat().st_mtime_ns
        self.assertIn("already built", self.build())
        self.assertEqual(self.out.stat().st_mtime_ns, before)

    def test_a_new_commit_is_built(self) -> None:
        self.build()
        (self.repo / "gallery_dl" / "version.py").write_text(
            '__version__ = "1.40.1-dev"\n')
        git("commit", "-q", "-am", "two", cwd=self.repo)
        self.build()
        self.assertEqual(self.version_in_zip(), "1.40.1-dev requests 2.8.0")

    def test_unreachable_the_last_one_stays(self) -> None:
        self.build()
        before = self.out.read_bytes()
        output = self.build(repo=Path(self.dir.name) / "nowhere")
        self.assertIn("stays", output)
        self.assertEqual(self.out.read_bytes(), before)

    def test_unreachable_and_none_built_the_pinned_one_comes(self) -> None:
        self.build(repo=Path(self.dir.name) / "nowhere")
        self.assertEqual(self.version_in_zip(), "1.32.21 requests 2.8.0")


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], "-v"])

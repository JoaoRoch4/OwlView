"""The buildapk package's own tests (stdlib unittest; Termux has no pytest).

Run from the project's root, on either side:
  python3 -m unittest discover -s buildapk/tests -t .
"""

from __future__ import annotations

import argparse
import io
import json
import os
import signal
import subprocess
import sys
import tempfile
import time
import unittest
from collections.abc import Callable
from pathlib import Path
from unittest import mock

from buildapk import cloud, cmakebuild, front, runner, stop
from buildapk.boost import KEEP_PREFIXES
from buildapk.checks import Job, Sources, ToolRunner, check_jobs, cpp
from buildapk.checks.astdump import AstDump
from buildapk import cli, common, targets
from buildapk.cli import CommandLine, make_parser
from buildapk.cmakebuild import CMakeBuild
from buildapk.common import native, termux, worker_command
from buildapk.gradle import GRADLE_FILE, MAVEN_LINE, Gradle
from buildapk.targets import (
    APK, APK_DEBUG, APK_MAX, APK_RELDEBUG, CLOUD, CLOUD_DEBUG,
    CLOUD_RELDEBUG, PC_APK, PC_APK_DEBUG, PC_APK_MAX, TERMUX, artifact,
    expand, for_here,
)
from buildapk.variant import APP_PACKAGE, CLASS_PACKAGE, Variant


class Where:
    """on_pc() as given in every module that asks it (common, targets,
    cli), while the with block lasts."""

    def __init__(self, pc: bool) -> None:
        self.patches = [mock.patch.object(module, "on_pc", lambda: pc)
                        for module in (common, targets, cli)]

    def __enter__(self) -> None:
        for patch in self.patches:
            patch.start()

    def __exit__(self, *_: object) -> None:
        for patch in self.patches:
            patch.stop()


class CommandLineTest(unittest.TestCase):
    def test_every_option_has_help_and_a_letter_of_its_own(self) -> None:
        parser = make_parser()
        letters: list[str] = []
        for action in parser._actions:  # pyright: ignore[reportPrivateUsage]
            hidden = action.help == argparse.SUPPRESS
            if "--native-rerun" not in action.option_strings and not hidden:
                self.assertTrue(action.help, action.option_strings)
            letters += [o for o in action.option_strings if len(o) == 2]
        self.assertEqual(len(letters), len(set(letters)))

    def test_letters_combine(self) -> None:
        parser = make_parser()
        args = parser.parse_args(["-bxl"])
        self.assertTrue(args.no_boost and args.max_optimization and args.log)
        args = parser.parse_args(["-xj4"])
        self.assertEqual(args.jobs, 4)
        args = parser.parse_args(["-xka", "-o", "ytdlp", "-o", "x.py"])
        self.assertEqual(args.only, ["ytdlp", "x.py"])
        self.assertTrue(args.check_only and args.ast)


class WatchTest(unittest.TestCase):
    def test_each_step_once_as_it_ends(self) -> None:
        def frame(done: int, failed: int = -1) -> list[str]:
            steps = ["Set up job", "Build", "Upload"]
            lines = ["Refreshing run status every 15 seconds.\n", "\n",
                     "* main Build APK · 1\n", "Triggered via push now\n",
                     "JOBS\n", "* apk (ID 9)\n"]
            for i, name in enumerate(steps):
                mark = "✓" if i < done else "X" if i == failed else "*"
                lines.append(f"  {mark} {name}\n")
            return lines

        shown: list[str] = []
        frames = frame(0) + frame(1) + frame(1) + frame(1, failed=1)

        def fake(args: list[str], show: Callable[[str], bool] = lambda _: True,
                 cwd: Path | None = None) -> tuple[int, list[str]]:
            del args, cwd
            for line in frames:
                if show(line):
                    shown.append(line)
            return 1, frames

        with mock.patch.object(cloud, "stream", fake), \
                mock.patch("builtins.print") as printed:
            self.assertEqual(cloud.CloudBuild.watch("1"), 1)
        steps = [str(call.args[0]) for call in printed.call_args_list
                 if " ✓ " in str(call.args[0]) or " X " in str(call.args[0])]
        self.assertEqual(len(steps), 2)  # Set up job ✓, Build X: once each.
        self.assertIn("✓ Set up job", steps[0])
        self.assertIn("X Build", steps[1])
        self.assertNotIn("Refreshing run status every 15 seconds.\n", shown)
        self.assertEqual(shown.count("JOBS\n"), 1)


class FrontCloudTest(unittest.TestCase):
    def test_natively_the_front_builds_in_the_cloud_too(self) -> None:
        # 2026-12-03: Termux has gh and the token (GH_TOKEN) since
        # 2026-11-25; -Ag started in Termux skipped the cloud and the worker
        # stopped with "no cloud build … run it from the container".
        args = argparse.Namespace(cloud=True, termux=False, no_install=True,
                                  unfreeze=False, check_only=False, port=None)
        for natively in (True, False):
            with mock.patch.object(front, "PyrightCheck"), \
                    mock.patch.object(front, "running_natively",
                                      lambda natively=natively: natively), \
                    mock.patch.object(front.CloudBuild, "build") as build:
                front.Front(args, [CLOUD]).prepare()
            build.assert_called_once_with([CLOUD])


class SourcesTest(unittest.TestCase):
    def test_a_database_through_another_path_to_the_project(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            real = Path(folder, "project")
            (real / "src").mkdir(parents=True)
            (real / "src/a.cpp").write_text('#include "a.h"\n')
            (real / "src/a.h").write_text("")
            link = Path(folder, "link")
            link.symlink_to(real)
            build = real / "build"
            build.mkdir()
            (build / "compile_commands.json").write_text(json.dumps([{
                "directory": str(link / "build"), "file": "../src/a.cpp",
                "command": "ccache clang++ -c ../src/a.cpp -o a.o"}]))
            cwd = os.getcwd()
            os.chdir(real)
            try:
                sources = Sources(Path("build"))
            finally:
                os.chdir(cwd)
            self.assertEqual([Path(p).name for p in sources.entries], ["a.cpp"])
            self.assertEqual([Path(p).name for p in sources.headers], ["a.h"])

    @staticmethod
    def tools(folder: str, compiler: str) -> list[str]:
        """The tools the jobs of a build made by `compiler` run, with a
        Termux home that holds llvm-22 only."""
        project = Path(folder, "project")
        (project / "src").mkdir(parents=True)
        (project / "src/a.cpp").write_text("")
        build = project / "build"
        (build / "CMakeFiles/4.3.0").mkdir(parents=True)
        (build / "CMakeFiles/4.3.0/CMakeCXXCompiler.cmake").write_text(
            'set(CMAKE_CXX_COMPILER "/ndk/bin/clang++")\n'
            f'set(CMAKE_CXX_COMPILER_VERSION "{compiler}")\n')
        (build / "compile_commands.json").write_text(json.dumps([{
            "directory": str(build), "file": "../src/a.cpp",
            "command": "clang++ -c ../src/a.cpp -o a.o"}]))
        home = Path(folder, "home")
        (home / "llvm-22/bin").mkdir(parents=True)
        cwd = os.getcwd()
        os.chdir(project)
        try:
            with mock.patch("buildapk.checks.sources.TERMUX_HOME", str(home)):
                sources = Sources(Path("build"))
        finally:
            os.chdir(cwd)
        jobs = sources.jobs(True, ["ast"])
        return sorted({job.command[0] for job in jobs
                       if job.kind in ("clangd", "clang-tidy", "clang-check",
                                       "ast")})

    def test_the_tools_of_the_llvm_that_made_the_build(self) -> None:
        # The android presets compile with clang 22 (~/llvm-22) since
        # 2026-11-29, whose PCH Termux's clang-check 21 can't read.
        with tempfile.TemporaryDirectory() as folder:
            bin_dir = Path(folder, "home/llvm-22/bin")
            self.assertEqual(self.tools(folder, "22.1.8"),
                             [str(bin_dir / "clang-check"),
                              str(bin_dir / "clang-tidy"),
                              str(bin_dir / "clangd")])

    def test_the_path_s_tools_without_that_llvm_beside_termux(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(self.tools(folder, "21.1.8"),
                             ["clang-check", "clang-tidy", "clangd"])


class DetachTest(unittest.TestCase):
    """The worker leaving the terminal, as each front starts it."""

    def detach_in_child(self, new_session: bool) -> int:
        code = ("from buildapk.worker import detach_from_terminal\n"
                "detach_from_terminal()\n")
        return subprocess.run([sys.executable, "-c", code],
                              cwd=Path(__file__).resolve().parents[2],
                              start_new_session=new_session,
                              check=False).returncode

    def test_from_a_terminal_job(self) -> None:  # The container's front.
        self.assertEqual(self.detach_in_child(False), 0)

    def test_already_leading_a_session(self) -> None:  # Termux's front.
        # setsid() and setpgrp() fail with EPERM there; it ended every run
        # started natively until 2026-10-25.
        self.assertEqual(self.detach_in_child(True), 0)


class StopTest(unittest.TestCase):
    """Stopping a run: its worker's whole group, and nothing else."""

    def sleeper(self, *marker: str) -> subprocess.Popen[bytes]:
        # A worker stand-in leading its group, with a child in it.
        code = ("import subprocess, time; subprocess.Popen(['sleep', '60']); "
                "time.sleep(60)")
        return subprocess.Popen([sys.executable, "-c", code, *marker],
                                start_new_session=True)

    def kill(self, pid: int) -> int:
        return subprocess.run([sys.executable, "-c", stop.KILL_GROUP,
                               str(pid)], check=False).returncode

    def test_a_worker_and_its_group(self) -> None:
        worker = self.sleeper("--native-rerun")
        time.sleep(0.5)
        self.assertEqual(self.kill(worker.pid), 0)
        self.assertEqual(worker.wait(timeout=5), -signal.SIGTERM)

    def test_not_another_process(self) -> None:
        # A .pid file of a killed run may name a pid reused since.
        other = self.sleeper()
        try:
            time.sleep(0.5)
            self.assertEqual(self.kill(other.pid), 3)
            self.assertIsNone(other.poll())
        finally:
            os.killpg(other.pid, signal.SIGKILL)
            other.wait()


class VariantTest(unittest.TestCase):
    """The two APKs: the app, and the debuggable one beside it."""

    def test_each_with_its_package_key_and_file(self) -> None:
        self.assertEqual(APK_MAX.variant.package, "com.rocha.owlview")
        self.assertEqual(APK_DEBUG.variant.package,
                         "com.rocha.owlview.debug")
        # The class keeps its own package (the Gradle namespace) in every
        # APK: the debuggable ones add their suffix to the installed id only.
        self.assertEqual(APK_MAX.variant.activity,
                         "com.rocha.owlview/"
                         "com.rocha.owlview.PlayerActivity")
        self.assertEqual(APK_DEBUG.variant.activity,
                         "com.rocha.owlview.debug/"
                         "com.rocha.owlview.PlayerActivity")
        self.assertTrue(APK.variant.keystore.endswith("release.keystore"))
        self.assertTrue(APK_DEBUG.variant.keystore.endswith("debug.keystore"))
        self.assertNotEqual(APK.signed_apk.name, APK_DEBUG.signed_apk.name)
        self.assertIn("/debug/", str(APK_DEBUG.unsigned_apk))
        self.assertIn("/release/", str(APK.unsigned_apk))

    def test_the_boost_never_freezes_either_app(self) -> None:
        """The app before OwlView (com.example.qtmediaplayer) stays installed
        beside it, with the user's playlists: a build freezes neither."""
        self.assertIn("com.rocha.owlview", KEEP_PREFIXES)
        self.assertIn("com.example.qtmediaplayer", KEEP_PREFIXES)

    def test_its_preset_is_a_debug_build(self) -> None:
        cwd = os.getcwd()
        os.chdir(Path(__file__).resolve().parents[2])
        try:
            cache = APK_DEBUG.configure_preset()["cacheVariables"]
        finally:
            os.chdir(cwd)
        self.assertEqual(cache["CMAKE_BUILD_TYPE"], "Debug")
        self.assertIn("-O0", cache["CMAKE_CXX_FLAGS_DEBUG"])

    def test_not_with_the_release_only_options(self) -> None:
        for extra in ("-x", "-p"):
            self.assertTrue(refused("-D", extra), extra)

    def test_rel_with_deb_info_is_the_debuggable_app_optimized(self) -> None:
        """-X: the debuggable APK of -D, its C++ in RelWithDebInfo, which Qt
        would deploy as a release unless told otherwise."""
        line = CommandLine(["-X"])
        line.check()
        target = line.target()
        self.assertEqual(target, APK_RELDEBUG)
        # A package of its own since 2026-11-20, beside the Debug one
        # (.reldebug since OwlView, the one registered with Google).
        self.assertEqual(target.variant.package,
                         "com.rocha.owlview.reldebug")
        self.assertEqual(target.signed_apk.name,
                         "MediaPlayerApp-reldebug-signed.apk")
        self.assertIn("/debug/", str(target.unsigned_apk))
        cwd = os.getcwd()
        os.chdir(Path(__file__).resolve().parents[2])
        try:
            cache = APK_RELDEBUG.configure_preset()["cacheVariables"]
        finally:
            os.chdir(cwd)
        self.assertEqual(cache["CMAKE_BUILD_TYPE"], "RelWithDebInfo")
        self.assertEqual(cache["QT_ANDROID_DEPLOYMENT_TYPE"], "DEBUG")
        self.assertIn("-g", cache["CMAKE_CXX_FLAGS_RELWITHDEBINFO"].split())
        for extra in ("-x", "-D", "-p"):
            self.assertTrue(refused("-X", extra), extra)


def refused(*flags: str) -> bool:
    """Whether the command line refuses flags: checked alone, never through
    runner.main, which runs a combination that is valid (a real build
    started from a test, 2026-11-20)."""
    with mock.patch("sys.stderr"):
        try:
            CommandLine(list(flags)).check()
        except SystemExit:
            return True
    return False


class AllTest(unittest.TestCase):
    """-A: every version, three apps side by side (the app, …debug and
    …reldebug), signed and installed, none opened; with -g the three from the
    cloud."""

    def targets(self, *flags: str) -> list[targets.Target]:
        line = CommandLine(["-A", *flags])
        line.check()
        return line.targets()

    def test_the_three_apps(self) -> None:
        # The app always at its fastest (-x's build; the user's request of
        # 2026-11-20): -A built it at the plain preset unless -x was given.
        with Where(pc=False):
            self.assertEqual(self.targets(),
                             [APK_MAX, APK_DEBUG, APK_RELDEBUG])
            self.assertEqual(self.targets("-x"),
                             [APK_MAX, APK_DEBUG, APK_RELDEBUG])
            # --opt-off: the plain preset, quicker to build.
            self.assertEqual(self.targets("-O"),
                             [APK, APK_DEBUG, APK_RELDEBUG])
        with Where(pc=True):
            self.assertEqual(self.targets(),
                             [PC_APK_MAX, PC_APK_DEBUG, targets.PC_APK_RELDEBUG])
        packages = {target.variant.package
                    for target in (APK, APK_DEBUG, APK_RELDEBUG)}
        self.assertEqual(packages, {"com.rocha.owlview",
                                    "com.rocha.owlview.debug",
                                    "com.rocha.owlview.reldebug"})
        self.assertEqual(len({target.signed_apk.name for target in
                              (APK, APK_DEBUG, APK_RELDEBUG)}), 3)

    def test_from_the_cloud(self) -> None:
        self.assertEqual(self.targets("-g"),
                         [CLOUD, CLOUD_DEBUG, CLOUD_RELDEBUG])
        self.assertEqual([artifact(t) for t in
                          (CLOUD, CLOUD_DEBUG, CLOUD_RELDEBUG)],
                         ["MediaPlayerApp-unsigned", "MediaPlayerApp-debug",
                          "MediaPlayerApp-relDbg"])
        self.assertEqual(CLOUD_RELDEBUG.variant.package,
                         "com.rocha.owlview.reldebug")
        for target in (CLOUD_DEBUG, CLOUD_RELDEBUG):
            self.assertIn("/debug/android-build-debug.apk",
                          str(target.unsigned_apk))
        self.assertEqual(len({t.build_dir for t in
                              (CLOUD, CLOUD_DEBUG, CLOUD_RELDEBUG)}), 3)
        cwd = os.getcwd()
        os.chdir(Path(__file__).resolve().parents[2])
        try:
            debug = CLOUD_DEBUG.configure_preset()["cacheVariables"]
            reldbg = CLOUD_RELDEBUG.configure_preset()["cacheVariables"]
        finally:
            os.chdir(cwd)
        self.assertEqual(debug["CMAKE_BUILD_TYPE"], "Debug")
        self.assertEqual(reldbg["CMAKE_BUILD_TYPE"], "RelWithDebInfo")
        self.assertEqual(reldbg["QT_ANDROID_DEPLOYMENT_TYPE"], "DEBUG")

    def test_termux_four_builds(self) -> None:
        self.assertEqual(self.targets("-t"),
                         [TERMUX, targets.TERMUX_DEBUG, targets.TERMUX_MAX,
                          targets.TERMUX_RELDEBUG])
        self.assertEqual(self.targets("-tg"),
                         [targets.TERMUX_CLOUD, targets.TERMUX_CLOUD_DEBUG,
                          targets.TERMUX_CLOUD_MAX,
                          targets.TERMUX_CLOUD_RELDEBUG])

    def test_one_alone_without_it(self) -> None:
        line = CommandLine(["-g"])
        line.check()
        self.assertEqual(line.targets(), [CLOUD])

    def test_nothing_to_open_or_follow(self) -> None:
        for extra in ("-l", "-p", "-k", "-D", "-X"):
            self.assertTrue(refused("-A", extra), extra)
        self.assertFalse(refused("-At"))

    def test_opt_off_only_with_all_here(self) -> None:
        for args in (["-O"], ["-AOg"], ["-AOx"]):
            with mock.patch("sys.argv", ["buildApk.py", *args]), \
                    mock.patch("sys.stderr"), self.assertRaises(SystemExit):
                runner.main(Path(__file__).resolve().parents[2])

    def test_the_cloud_runs_told_apart_by_their_title(self) -> None:
        runs = [{"databaseId": 1, "displayTitle": "Fix the rail",
                 "conclusion": "success"},
                {"databaseId": 2, "displayTitle": "Build APK (debug)",
                 "conclusion": ""},
                {"databaseId": 3, "displayTitle": "Build APK (relDbg)",
                 "conclusion": ""}]
        for target, wanted in ((CLOUD, 1), (CLOUD_DEBUG, 2),
                               (CLOUD_RELDEBUG, 3)):
            self.assertEqual([r["databaseId"] for r in
                              cloud.CloudBuild.runs_of(target, runs)],
                             [wanted])
        self.assertEqual(cloud.CloudBuild.dispatch_inputs(CLOUD), [])
        self.assertEqual(cloud.CloudBuild.dispatch_inputs(CLOUD_RELDEBUG),
                         ["-f", "variant=relDbg"])

    def test_the_workflow_knows_each_variant(self) -> None:
        root = Path(__file__).resolve().parents[2]
        workflow = (root / ".github/workflows/build-apk.yml").read_text()
        self.assertIn("options: [release, debug, relDbg]", workflow)
        self.assertIn("format('Build APK ({0})', inputs.variant)", workflow)
        self.assertIn("name: MediaPlayerApp-${{ env.VARIANT }}", workflow)
        for target in (CLOUD, CLOUD_DEBUG, CLOUD_RELDEBUG):
            self.assertIn(f"'{target.preset}'", workflow)

    def test_cmake_names_the_reldbg_package_for_gradle(self) -> None:
        root = Path(__file__).resolve().parents[2]
        cmake = (root / "CMakeLists.txt").read_text()
        gradle = (root / "android/build.gradle.kts").read_text()
        self.assertIn('set(debug_suffix ".reldebug")', cmake)
        self.assertIn("qtmediaplayer.properties", cmake)
        self.assertIn('flavour.getProperty("debugSuffix", ".debug")', gradle)
        # The installed id, never the classes' namespace (QT_ANDROID_PACKAGE_
        # NAME), which the JNI names and the manifest's classes follow. Both
        # are macros of src/core/addresses.h since 2026-12-03 (every address
        # a macro), read there by the configure: the id is OWL_APP_ID, which
        # has to be the step's APP_PACKAGE, and the namespace OWL_JAVA_PACKAGE,
        # its CLASS_PACKAGE.
        self.assertIn('applicationId = addresses["OWL_APP_ID"]', gradle)
        self.assertIn('QT_ANDROID_PACKAGE_NAME "${OWL_JAVA_PACKAGE}"', cmake)
        addresses = (root / "src/core/addresses.h").read_text()
        self.assertIn(f'#define OWL_APP_ID "{APP_PACKAGE}"', addresses)
        self.assertIn(f'#define OWL_JAVA_PACKAGE "{CLASS_PACKAGE}"', addresses)

    def test_the_java_step_reads_the_kotlin_gradle_file(self) -> None:
        """The step java lists the Maven libraries of build.gradle.kts, whose
        configurations are strings ("implementation"("g:a:v"))."""
        root = Path(__file__).resolve().parents[2]
        found = MAVEN_LINE.findall((root / GRADLE_FILE).read_text())
        self.assertIn(("classpath", "com.android.tools.build:gradle:9.4.1"),
                      found)
        self.assertIn(("implementation", "androidx.core:core:1.19.1"), found)
        self.assertIn(("implementation",
                       "org.jetbrains.kotlin:kotlin-bom:2.4.21"), found)
        self.assertEqual(MAVEN_LINE.findall("    implementation 'a.b:c:1'\n"),
                         [("implementation", "a.b:c:1")])


class TermuxTest(unittest.TestCase):
    """Termux:X11's builds: -tD and -tX here, -tg and its variants from
    build-termux.yml (termux-docker on an arm64 runner)."""

    def target(self, *flags: str) -> targets.Target:
        line = CommandLine(list(flags))
        line.check()
        return line.target()

    def test_each_build_here(self) -> None:
        self.assertEqual(self.target("-t"), TERMUX)
        self.assertEqual(self.target("-tD"), targets.TERMUX_DEBUG)
        self.assertEqual(self.target("-tX"), targets.TERMUX_RELDEBUG)
        self.assertEqual(self.target("-tx"), targets.TERMUX_MAX)
        cwd = os.getcwd()
        os.chdir(Path(__file__).resolve().parents[2])
        try:
            for target, kind in ((targets.TERMUX_DEBUG, "Debug"),
                                 (targets.TERMUX_RELDEBUG, "RelWithDebInfo")):
                preset = target.configure_preset()
                self.assertEqual(preset["cacheVariables"]["CMAKE_BUILD_TYPE"],
                                 kind)
                self.assertEqual(Path(expand(preset["binaryDir"])).name,
                                 target.build_dir.name)
                self.assertEqual(target.build_dir.name, f"build-{target.preset}")
        finally:
            os.chdir(cwd)

    def test_each_build_from_the_cloud(self) -> None:
        for flags, cloud_name in ((["-tg"], "release"), (["-tDg"], "debug"),
                                  (["-txg"], "max"), (["-tXg"], "relDbg")):
            target = self.target(*flags)
            self.assertTrue(target.is_termux)
            self.assertEqual(target.cloud, cloud_name)
            self.assertEqual(target.workflow, "build-termux.yml")
            self.assertEqual(artifact(target),
                             f"MediaPlayerApp-termux-{cloud_name}")
            self.assertEqual(cloud.run_title(target),
                             f"Build Termux ({cloud_name})")
            self.assertEqual(cloud.CloudBuild.dispatch_inputs(target),
                             ["-f", f"variant={cloud_name}"])
            self.assertEqual(targets.artifact_file(target).name,
                             f"MediaPlayerApp-{target.preset}.tar.gz")
        self.assertEqual(cloud.CloudBuild.label(targets.TERMUX_CLOUD_MAX),
                         "cloud (termux, max)")
        self.assertEqual(cloud.CloudBuild.label(CLOUD), "cloud")
        self.assertEqual(cloud.CloudBuild.label(CLOUD_DEBUG), "cloud (debug)")

    def test_the_debuggable_apks_alone_from_the_cloud(self) -> None:
        self.assertEqual(self.target("-Dg"), CLOUD_DEBUG)
        self.assertEqual(self.target("-Xg"), CLOUD_RELDEBUG)

    def test_the_workflow_knows_each_variant(self) -> None:
        root = Path(__file__).resolve().parents[2]
        workflow = (root / ".github/workflows/build-termux.yml").read_text()
        self.assertIn("options: [release, debug, max, relDbg]", workflow)
        self.assertIn("MediaPlayerApp-termux-${{ env.VARIANT }}", workflow)
        for target in (targets.TERMUX_CLOUD_DEBUG, targets.TERMUX_CLOUD_MAX,
                       targets.TERMUX_CLOUD_RELDEBUG):
            self.assertIn(f"'{target.preset}'", workflow)
        self.assertIn("ubuntu-24.04-arm", workflow)


class CheckJobsTest(unittest.TestCase):
    def test_files_at_once_by_free_memory(self) -> None:
        for free, jobs in ((0, 1), (1199, 1), (1900, 2), (2100, 2),
                           (9000, 3)):
            with mock.patch.object(cpp, "available_mb", return_value=free):
                self.assertEqual(check_jobs(), jobs, free)

    def test_results_kept_as_they_come(self) -> None:
        # A run killed midway (lmkd) keeps what was checked before.
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "src").mkdir()
            for name in ("a", "b"):
                (root / f"src/{name}.cpp").write_text("")
            build = root / "build"
            build.mkdir()
            (build / "compile_commands.json").write_text(json.dumps([
                {"directory": str(build), "file": f"../src/{name}.cpp",
                 "command": f"clang++ -c ../src/{name}.cpp -o {name}.o"}
                for name in ("a", "b")]))
            calls: list[str] = []

            class Killed(ToolRunner):  # Killed at the second file.
                def run(self, job: Job, scratch: str) -> tuple[int, str]:
                    calls.append(job.path)
                    if len(calls) > 1:
                        raise KeyboardInterrupt
                    return 0, ""

            cwd = os.getcwd()
            os.chdir(root)
            try:
                # A runner of its own: the stop it gets stays with it.
                with mock.patch.object(cpp, "TOOLS", Killed()), \
                        self.assertRaises(KeyboardInterrupt):
                    cpp.CppChecks(Path("build"), False, ["ast"], [],
                                  False).run(1)
                state = json.loads((build / "lint/state.json").read_text())
            finally:
                os.chdir(cwd)
            self.assertEqual(list(state), ["ast:src/a.cpp"])


class NativelyTest(unittest.TestCase):
    def test_the_containers_uv_python_is_not_termux(self) -> None:
        # 2026-12-03: uv's Python in the container gives its real path as
        # sys.prefix, the rootfs under Termux's PREFIX; buildApk and
        # build_elf.py took the container for native Termux.
        rootfs = (f"{common.PREFIX}/var/lib/proot-distro/containers/fedora/"
                  "rootfs/home/joao/.local/share/uv/python/cpython-3.15")
        with mock.patch.object(sys, "prefix", rootfs), \
                mock.patch.object(common, "android", lambda: False):
            self.assertFalse(common.running_natively())

    def test_termux_python_anywhere_is_native(self) -> None:
        # Termux's own 3.15 lives in ~/python-3.15, not under PREFIX.
        with mock.patch.object(sys, "prefix",
                               f"{common.TERMUX_HOME}/python-3.15"), \
                mock.patch.object(common, "android", lambda: True):
            self.assertTrue(common.running_natively())


class WorkerCommandTest(unittest.TestCase):
    def test_the_elf_only_while_newer_than_every_source(self) -> None:
        with tempfile.TemporaryDirectory() as folder, Where(pc=False):
            cwd = os.getcwd()
            os.chdir(folder)
            try:
                Path("buildapk").mkdir()
                Path("buildApk.py").write_text("")
                Path("buildapk/common.py").write_text("")
                self.assertEqual(worker_command()[1:], ["buildApk.py"])
                Path("buildApk-termux").write_text("")
                os.utime("buildApk-termux", (2e9, 2e9))
                self.assertEqual(worker_command(), ["./buildApk-termux"])
                # Outside the ELF: no reason to leave it.
                Path("buildapk/build_elf.py").write_text("")
                Path("buildapk/tests").mkdir()
                Path("buildapk/tests/test_x.py").write_text("")
                for name in ("build_elf.py", "tests/test_x.py"):
                    os.utime(f"buildapk/{name}", (3e9, 3e9))
                self.assertEqual(worker_command(), ["./buildApk-termux"])
                os.utime("buildapk/common.py", (3e9, 3e9))  # Edited since.
                self.assertEqual(worker_command()[1:], ["buildApk.py"])
            finally:
                os.chdir(cwd)


class AstDumpTest(unittest.TestCase):
    """The AST keeps the file's own declarations, readable."""

    def test_keeps_the_files_own_declarations(self) -> None:
        with tempfile.TemporaryDirectory() as root:
            src = os.path.join(root, "src")
            qt = "/qt/include/QtCore/qobject.h"
            dump = "\n".join([
                "TranslationUnitDecl 0x1 <<invalid sloc>> <invalid sloc>",
                f"|-CXXRecordDecl 0x2 <{qt}:10:1, line:20:1> line:10:7 class QObject",
                f"|-CXXRecordDecl 0x3 <{src}/a.h:3:1, line:9:1> line:3:7 class A",
                "| |-AccessSpecDecl 0x4 </qt/include/QtCore/qtmetamacros.h:139:18> public",
                "| |-VarDecl 0x5 <line:143:5> col:30 staticMetaObject",
                f"| `-CXXMethodDecl 0x6 <{src}/a.h:5:3, col:20> col:8 run 'void ()'",
                # Only a line: still a.h, the last file printed.
                "|-FunctionDecl 0x7 prev 0x6 <line:12:1, col:9> col:6 helper",
                f"|-FunctionDecl 0x8 <{src}/a.cpp:4:1, line:6:1> line:4:9 A::run",
                "| `-CompoundStmt 0x9 <col:15, line:6:1>",
                f"`-CXXRecordDecl 0xa <{src}/b.h:1:1> col:7 class B",
                ""])
            out = io.StringIO()
            kept = AstDump(os.path.join(src, "a.cpp"), root).filter(
                io.StringIO(dump), out)
            text = out.getvalue()
        self.assertEqual(kept, 3)
        self.assertIn("class A", text)
        self.assertIn("<src/a.h:3:1, line:9:1>", text)
        self.assertIn("run 'void ()'", text)
        self.assertIn("helper", text)
        self.assertIn("<src/a.cpp:4:1, line:6:1>", text)
        self.assertNotIn("QObject", text)
        self.assertNotIn("staticMetaObject", text)  # Q_OBJECT's.
        self.assertNotIn("class B", text)
        self.assertNotIn("0x", text)


class GradlePropertiesTest(unittest.TestCase):
    def test_pairs_comments_and_a_missing_file(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder, "gradle.properties")
            path.write_text("# a comment\n! another\n\norg.gradle.jvmargs="
                            "-Xmx1536m -Dx=y\n  android.useAndroidX = true\n")
            self.assertEqual(Gradle.properties(path), {
                "org.gradle.jvmargs": "-Xmx1536m -Dx=y",
                "android.useAndroidX": "true"})
            self.assertEqual(Gradle.properties(Path(folder, "none")), {})


class PcTest(unittest.TestCase):
    """On the PC (no Termux, no `native`): everything runs here, with the
    presets pc-*."""

    def setUp(self) -> None:
        here = Where(pc=True)
        here.__enter__()
        self.addCleanup(here.__exit__)

    def test_commands_run_here_without_native(self) -> None:
        self.assertEqual(native("cmake", "--build"), ["cmake", "--build"])
        self.assertEqual(termux("A=1", "adb"), ["env", "A=1", "adb"])

    def test_the_pcs_own_elf_while_newer_than_every_source(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            cwd = os.getcwd()
            os.chdir(folder)
            try:
                Path("buildapk").mkdir()
                Path("buildApk.py").write_text("")
                Path("buildApk-termux").write_text("")  # Not the PC's.
                os.utime("buildApk-termux", (2e9, 2e9))
                self.assertEqual(worker_command(),
                                 [sys.executable, "buildApk.py"])
                Path("buildApk-linux").write_text("")
                os.utime("buildApk-linux", (2e9, 2e9))
                self.assertEqual(worker_command(), ["./buildApk-linux"])
                # Other programs' Python under buildapk/: not its sources.
                for name in ("build/windows/python/x.py", ".venv-linux/y.py"):
                    Path("buildapk", name).parent.mkdir(parents=True)
                    Path("buildapk", name).write_text("")
                    os.utime(Path("buildapk", name), (3e9, 3e9))
                self.assertEqual(worker_command(), ["./buildApk-linux"])
            finally:
                os.chdir(cwd)

    def test_the_apks_build_from_the_pc_presets(self) -> None:
        self.assertEqual(for_here(APK), PC_APK)
        self.assertEqual(for_here(APK_MAX), PC_APK_MAX)
        self.assertEqual(for_here(APK_DEBUG), PC_APK_DEBUG)
        self.assertEqual(for_here(CLOUD), CLOUD)
        for target in (PC_APK, PC_APK_MAX, PC_APK_DEBUG):
            self.assertTrue(target.configure_preset()["cacheVariables"])

    def test_the_keys_are_the_pcs_own(self) -> None:
        home = str(Path.home())
        self.assertEqual(Variant(False).keystore,
                         f"{home}/.android/release.keystore")
        self.assertEqual(Variant(False).keystore_pass,
                         f"file:{home}/.android/release.pass")

    def test_preset_values_expand_the_environment(self) -> None:
        with mock.patch.dict(os.environ, {"VCPKG_ROOT": "/v"}):
            self.assertEqual(expand("$env{VCPKG_ROOT}/x;${sourceDir}/t"),
                             f"/v/x;{os.getcwd()}/t")

    def test_the_phone_only_options_are_refused(self) -> None:
        for flags in (["-t"], ["-p"], ["-u"]):
            with self.assertRaises(SystemExit), \
                    mock.patch("sys.stderr", io.StringIO()):
                CommandLine(flags).check()


class WindowsTest(unittest.TestCase):
    def test_linux_and_windows_told_apart(self) -> None:
        with Where(pc=True):
            with mock.patch.object(sys, "platform", "linux"):
                self.assertEqual(common.system(), "Linux")
            with mock.patch.object(sys, "platform", "win32"):
                self.assertEqual(common.system(), "Windows")
        with Where(pc=False):
            self.assertEqual(common.system(), "Termux")

    def test_windows_stops_before_anything_runs(self) -> None:
        with Where(pc=True), \
                mock.patch.object(runner, "on_windows", lambda: True), \
                mock.patch.object(sys, "argv", ["buildApk.py", "-x"]), \
                mock.patch.object(runner, "Front") as front, \
                mock.patch("sys.stderr", io.StringIO()) as err:
            self.assertEqual(runner.main(Path.cwd()), 2)
        front.assert_not_called()
        self.assertIn("Windows", err.getvalue())


class PhoneTest(unittest.TestCase):
    def test_the_phone_keeps_native_and_its_presets(self) -> None:
        with Where(pc=False), \
                mock.patch.object(common, "running_natively", lambda: False):
            self.assertEqual(native("cmake"), ["native", "cmake"])
            self.assertEqual(for_here(APK), APK)
            self.assertNotEqual(for_here(TERMUX), PC_APK)


class ConfigureTest(unittest.TestCase):
    """configure() skips CMake only on a configure that finished."""

    @staticmethod
    def runs_cmake(files: list[str]) -> bool:
        """Whether configure() runs CMake with these files in build/, each
        newer than CMakePresets.json."""
        cwd = os.getcwd()
        with tempfile.TemporaryDirectory() as folder:
            os.chdir(folder)
            try:
                presets = Path("CMakePresets.json")
                presets.write_text("{}")
                old = time.time() - 60
                os.utime(presets, (old, old))
                Path("build").mkdir()
                for name in files:
                    Path("build", name).write_text("")
                commands: list[list[str]] = []

                def ran(args: list[str]) -> tuple[int, list[str]]:
                    commands.append(args)
                    return 0, []

                with mock.patch.object(cmakebuild, "stream", ran), \
                        mock.patch("builtins.print"):
                    CMakeBuild(targets.Target(
                        "android", Path("build"), "C++")).configure()
                return bool(commands)
            finally:
                os.chdir(cwd)

    def test_not_again_on_a_finished_configure(self) -> None:
        self.assertFalse(self.runs_cmake(["CMakeCache.txt", "build.ninja"]))

    def test_again_after_a_failed_one(self) -> None:
        # A failed generate step leaves the cache without build.ninja (-D's
        # first configure on the phone, 2026-11-14), and ninja can't build.
        self.assertTrue(self.runs_cmake(["CMakeCache.txt"]))

    def test_without_a_cache(self) -> None:
        self.assertTrue(self.runs_cmake([]))


class VcpkgInputsTest(unittest.TestCase):
    def test_every_overlay_port_and_triplet_counts(self) -> None:
        cwd = os.getcwd()
        with tempfile.TemporaryDirectory() as folder:
            os.chdir(folder)
            try:
                for name in ("vcpkg.json", "ports/ffmpeg/0060-new.patch",
                             "ports/curl/portfile.cmake",
                             "triplets/arm64-android36.cmake"):
                    Path(name).parent.mkdir(parents=True, exist_ok=True)
                    Path(name).write_text("")
                inputs = {str(path) for path in CMakeBuild.vcpkg_inputs()}
            finally:
                os.chdir(cwd)
        # A new port or patch is a new file, a removed one changes its
        # folder: both newer than the last install's stamp.
        self.assertLessEqual({"vcpkg.json", "ports", "ports/curl",
                              "ports/ffmpeg/0060-new.patch",
                              "ports/curl/portfile.cmake", "triplets",
                              "triplets/arm64-android36.cmake"}, inputs)
        self.assertNotIn("vcpkg-configuration.json", inputs)  # Not there.


if __name__ == "__main__":
    unittest.main()


class DaemonsTest(unittest.TestCase):
    """The user's request (2026-11-25): a build leaves no daemon or JVM it
    started running, Gradle's or Kotlin's, whatever its end."""

    def fake_proc(self, root: Path, processes: dict[int, list[str]]) -> None:
        for pid, argv in processes.items():
            (root / str(pid)).mkdir()
            (root / str(pid) / "cmdline").write_bytes(
                b"\0".join(arg.encode() for arg in argv) + b"\0")
        (root / "self").mkdir()  # Not a pid: skipped.

    def test_kotlin_daemons_found_in_proc(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            self.fake_proc(root, {
                100: ["java", "-cp", "k.jar",
                      "org.jetbrains.kotlin.daemon.KotlinCompileDaemon",
                      "--daemon-runFilesPath", "/x"],
                200: ["java", "-cp", "g.jar",
                      "org.gradle.launcher.daemon.bootstrap.GradleDaemon"],
                300: ["bash", "-c", "echo KotlinCompileDaemon"],
            })
            self.assertEqual(Gradle.kotlin_daemons(root), [100])

    def test_stop_kotlin_signals_each_daemon(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            self.fake_proc(root, {
                7: ["java", "org.jetbrains.kotlin.daemon.KotlinCompileDaemon"]})
            with mock.patch.object(os, "kill") as kill:
                self.assertEqual(Gradle.stop_kotlin(root), 1)
            kill.assert_called_once_with(7, signal.SIGTERM)

    def test_a_build_stops_them_at_the_end_even_failing(self) -> None:
        from buildapk.common import Failure
        from buildapk.worker import Worker
        with tempfile.TemporaryDirectory() as folder, \
                mock.patch("buildapk.worker.detach_from_terminal"), \
                mock.patch("signal.signal"), \
                mock.patch.object(Worker, "environment"), \
                mock.patch.object(Worker, "steps",
                                  side_effect=Failure("broken")), \
                mock.patch.object(Gradle, "stop") as stop_gradle, \
                mock.patch.object(Gradle, "stop_kotlin") as stop_kotlin, \
                mock.patch("sys.stderr", io.StringIO()):
            args = make_parser().parse_args([])
            worker = Worker(args, [APK], Path(folder) / "run.log")
            self.assertEqual(worker.run(), 1)
        stop_gradle.assert_called_once_with()
        stop_kotlin.assert_called_once_with()

    def test_a_cloud_run_starts_none_and_stops_none(self) -> None:
        from buildapk.worker import Worker
        with tempfile.TemporaryDirectory() as folder, \
                mock.patch("buildapk.worker.detach_from_terminal"), \
                mock.patch("signal.signal"), \
                mock.patch.object(Worker, "environment"), \
                mock.patch.object(Worker, "steps"), \
                mock.patch.object(Gradle, "stop") as stop_gradle, \
                mock.patch.object(Gradle, "stop_kotlin") as stop_kotlin, \
                mock.patch("sys.stdout", io.StringIO()):
            args = make_parser().parse_args(["-g"])
            worker = Worker(args, [CLOUD], Path(folder) / "run.log")
            worker.run()
        stop_gradle.assert_not_called()
        stop_kotlin.assert_not_called()


class AllCycleTest(unittest.TestCase):
    """The user's request (2026-11-25): -A doesn't repeat the cycle. Every
    build first, then every check (Gradle stopped once), the installs, and
    only then the freeze undone and the daemons stopped."""

    def run_steps(self, argv: list[str],
                  targets: list[targets.Target]) -> list[str]:
        from buildapk.worker import Worker
        order: list[str] = []

        class Recorder:
            def __init__(self, *_: object) -> None:
                pass

            def __enter__(self) -> Recorder:
                order.append("freeze")
                return self

            def __exit__(self, *_: object) -> None:
                order.append("unfreeze")

        with tempfile.TemporaryDirectory() as folder, \
                Where(False), \
                mock.patch("buildapk.worker.Battery.check"), \
                mock.patch("buildapk.worker.Boost", Recorder), \
                mock.patch.object(Worker, "build",
                                  lambda _self, t: order.append(
                                      f"build {t.preset}")), \
                mock.patch.object(Worker, "lint",
                                  lambda _self, t=None: order.append(
                                      f"check {t.preset if t else '-'}")), \
                mock.patch.object(Worker, "install_all",
                                  lambda _self: order.append("install")):
            args = make_parser().parse_args(argv)
            Worker(args, targets, Path(folder) / "run.log").steps()
        return order

    def test_all_builds_everything_then_checks_then_installs(self) -> None:
        all_three = [APK_MAX, APK_DEBUG, APK_RELDEBUG]
        order = self.run_steps(["-A", "-C"], all_three)
        self.assertEqual(order, [
            "freeze",
            *[f"build {t.preset}" for t in all_three],
            *[f"check {t.preset}" for t in all_three],
            "install",
            "unfreeze",
        ])

    # One APK opens once installed: the freeze is undone before, or a
    # frozen app wouldn't open.
    def test_one_build_unfreezes_before_installing(self) -> None:
        order = self.run_steps([], [APK])
        self.assertEqual(order, ["freeze", f"build {APK.preset}",
                                 f"check {APK.preset}", "unfreeze",
                                 "install"])

    # The checks of -A stop Gradle's daemon once, not before each.
    def test_checks_stop_gradle_once(self) -> None:
        from buildapk.worker import Worker
        with tempfile.TemporaryDirectory() as folder, \
                mock.patch("buildapk.worker.Lint") as lint, \
                mock.patch.object(Gradle, "stop") as stop_gradle:
            lint.return_value.run.return_value = None
            args = make_parser().parse_args(["-A", "-C"])
            worker = Worker(args, [APK_MAX, APK_DEBUG, APK_RELDEBUG],
                            Path(folder) / "run.log")
            for each in worker.targets:
                worker.lint(each)
        stop_gradle.assert_called_once_with()

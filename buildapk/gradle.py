"""The Java side of the APK's build: the JDK, Gradle, Maven (java.py until
2026-10-25)."""

from __future__ import annotations

import os
import re
import subprocess
from pathlib import Path

from .common import Failure, TERMUX_HOME, capture, step, stream
from .runlog import LOGS
from .targets import Target


# The Java side of the APK's build (2026-10-25, the user's request: more logs,
# Gradle and Maven above all). androiddeployqt runs gradlew with nothing but
# assembleRelease (--info only when it runs --verbose itself), so Gradle's
# settings go in through GRADLE_OPTS as -D properties, which need no
# reconfigure.
GRADLE_HOME = Path(f"{TERMUX_HOME}/.gradle")


# A Maven coordinate in android/build.gradle: classpath, implementation, api,
# platform(...).
MAVEN_LINE = re.compile(r"""^\s*(classpath|implementation|api)\s*\(?\s*"""
                        r"""(?:platform\()?['"]([^'"\s]+:[^'"\s]+)['"]""", re.M)


REPOSITORY = re.compile(r"^\s*(google\(\)|mavenCentral\(\)|maven\s*\{[^}]*\})",
                        re.M)


# Gradle's settings worth seeing, as they apply: ~/.gradle/gradle.properties
# wins over the project's (androiddeployqt's copy of Qt's template).
GRADLE_KEYS = ("org.gradle.jvmargs", "org.gradle.workers.max",
               "org.gradle.parallel", "org.gradle.caching",
               "org.gradle.configuration-cache", "org.gradle.daemon.idletimeout",
               "kotlin.compiler.execution.strategy",
               "android.aapt2FromMavenOverride")


# --verbose: Gradle at info (each Maven download is logged then), every
# deprecation, and whole stack traces.
VERBOSE_GRADLE = ("-Dorg.gradle.logging.level=info",
                  "-Dorg.gradle.warning.mode=all",
                  "-Dorg.gradle.logging.stacktrace=all")


class Gradle:
    """The APK's Java side for one target: what it builds with, its Gradle
    daemons, the Maven libraries it resolved."""

    def __init__(self, target: Target) -> None:
        self.target = target
        self.android_build = target.build_dir / "android-build"

    @staticmethod
    def properties(path: Path) -> dict[str, str]:
        """A .properties file's key=value lines; {} when there is none."""
        try:
            text = path.read_text(errors="replace")
        except OSError:
            return {}
        pairs: dict[str, str] = {}
        for line in text.splitlines():
            line = line.strip()
            if line and not line.startswith(("#", "!")) and "=" in line:
                key, value = line.split("=", 1)
                pairs[key.strip()] = value.strip()
        return pairs

    def report(self, verbose: bool) -> None:
        """The step java: what the Java side builds with, the JDK, Gradle,
        the Maven repositories and libraries, and Gradle's settings as they
        apply."""
        with step("java"):
            java_home = os.environ.get("JAVA_HOME", "")
            java = str(Path(java_home, "bin/java")) if java_home else "java"
            print(f"JAVA_HOME={java_home or '(unset: the default java)'}")
            _, out = capture([java, "-version"], timeout=60)
            for line in out.strip().splitlines():
                print(f"  {line}")
            wrapper = self.properties(
                Path("android/gradle/wrapper/gradle-wrapper.properties"))
            url = wrapper.get("distributionUrl", "").replace("\\:", ":")
            print(f"gradle: {url.rsplit('/', 1)[-1] or '(no wrapper)'}")
            gradle_file = Path("android/build.gradle").read_text(
                errors="replace")
            repositories = sorted(set(REPOSITORY.findall(gradle_file)))
            print(f"maven repositories: {', '.join(repositories) or '(none)'}")
            for kind, coordinate in MAVEN_LINE.findall(gradle_file):
                print(f"  {kind:<14} {coordinate}")
            project = self.properties(self.android_build /
                                      "gradle.properties")
            user = self.properties(GRADLE_HOME / "gradle.properties")
            print("gradle settings (~/.gradle wins over the project's):")
            for key in GRADLE_KEYS:
                if key in user:
                    print(f"  {key}={user[key]}  (~/.gradle)")
                elif key in project:
                    print(f"  {key}={project[key]}  (project)")
            if verbose:
                print(f"GRADLE_OPTS={os.environ.get('GRADLE_OPTS', '')}")

    @staticmethod
    def daemon_tail(lines: int = 40) -> None:
        """The end of the newest Gradle daemon log: the JVM's own errors
        (out of memory, a crash) land there, not in the build's output."""
        logs = sorted(GRADLE_HOME.glob("daemon/*/daemon-*.out.log"),
                      key=lambda path: path.stat().st_mtime)
        if not logs:
            return
        print(f"\n==> {logs[-1]} (its last {lines} lines)")
        text = logs[-1].read_text(errors="replace").splitlines()
        for line in text[-lines:]:
            print(f"  {line}")

    def stop(self) -> None:
        """Gradle's daemons stopped before the C++ checks: idle, one keeps
        its heap (-Xmx1536m in ~/.gradle/gradle.properties) for the idle
        timeout, 10 minutes, right while the checks need about 700 MB a file
        (on 2026-10-25 lmkd killed Termux there). The next build starts one
        again."""
        if not (self.android_build / "gradlew").exists():
            return
        try:
            done = subprocess.run(["./gradlew", "--stop"],
                                  cwd=self.android_build,
                                  capture_output=True, text=True,
                                  errors="replace", timeout=120, check=False)
        except subprocess.TimeoutExpired:
            print("(gradle --stop took over 2 minutes: left as it is)")
            return
        said = (done.stdout + done.stderr).strip().splitlines()
        print(f"gradle: {said[-1] if said else f'--stop gave {done.returncode}'}")

    def maven_tree(self) -> None:
        """--verbose: the Maven libraries as Gradle resolved them, every
        version and what pulled it in, into logs/; the direct ones shown."""
        out = LOGS / f"maven-{self.target.preset}.txt"
        with step("maven (resolved libraries)"):
            code, lines = stream(
                ["./gradlew", "-q", "--no-configuration-cache",
                 "dependencies", "--configuration", "releaseRuntimeClasspath"],
                show=lambda line: line.startswith(("+--- ", "\\--- ")),
                cwd=self.android_build)
            LOGS.mkdir(exist_ok=True)
            out.write_text("".join(lines))
            print(f"the whole tree: {out}")
            if code != 0:
                raise Failure("gradlew dependencies failed (see above)")

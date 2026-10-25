"""Builds the APK from the C++ and QML sources and updates it on the phone.

With --termux it builds the app for Termux:X11 instead (preset termux, in
build-termux/: Termux's own Qt, as a Linux app) and opens it there with
run-termux.sh; sign and install don't apply.

Steps, each timed:
  boost      unless --no-boost, for the steps up to the build: battery saver
             off and ColorOS's high performance mode on; the apps running
             force-stopped and suspended (pm suspend), but for Termux, the
             security and VPN apps, the home screen, the keyboard and what
             plays sound; cached processes killed. Undone afterwards (step
             unboost), even on failure; a run that dies leaves
             .buildApk-boost.json, which the next run (or --unfreeze) undoes;
  clean      with --clean, or when the build dir was configured with another
             toolchain than the preset's (CMake ignores a new one on an
             existing cache);
  vcpkg      vcpkg.json's libraries, built by Termux's vcpkg for the preset's
             triplet (arm64-android36 with the NDK; arm64-termux for --termux)
             into <build dir>/vcpkg_installed, when the manifest or the preset
             changed since the last install.
             The preset's toolchain (vcpkg.cmake) runs the same install at
             every CMake run, but only into a log file: here it shows, and
             CMake then finds everything installed;
  configure  cmake --preset <preset>, only when there is no CMake cache yet or
             CMakePresets.json changed since (ninja reruns CMake by itself when
             a CMakeLists.txt, vcpkg.json or vcpkg-configuration.json changes);
  java       for the APK: the JDK (java -version, JAVA_HOME), the Gradle
             wrapper's version, the Maven repositories and libraries of
             android/build.gradle, and Gradle's settings as they apply
             (~/.gradle/gradle.properties wins over the project's);
  build      cmake --build --preset <preset>: C++, QML and, for the APK,
             androiddeployqt and Gradle (target apk). Retried once when ld.lld
             dies with Android's random "Pointer tag ... was truncated" abort.
             When Gradle fails, the end of its daemon's log too (the JVM's own
             errors land there);
  maven      with --verbose: the Maven libraries as Gradle resolved them,
             versions and what pulled each in, into logs/maven-<preset>.txt;
  lint       the checks, in this script (lint.py and cmake/checks.py until
             2026-10-25): qmllint (untyped QML fails too), clangd --check,
             clang-tidy and clang-check --analyze on every file (those that
             changed: the rest keep their result); a finding stops the run,
             nothing is installed. --no-check skips it; --ast, --ir, --asm
             and --doc also write each source's AST as text, LLVM IR,
             assembly, or the API by Doxygen. --check-only runs this step
             alone, on the build dir as it is, and --only narrows it. Before
             all of it, in the container: pyright in strict mode on the
             project's Python (pyrightconfig.json);
  sign       apksigner with the release key (Termux's
             ~/.android/release.keystore, its password in release.pass);
  install    adb install -r, to the phone over wireless debugging, connecting
             Termux's adb when it isn't (see adb_serial); without adb, pm
             install through rish (Shizuku).
             Never Android's installer, which calls Play Protect: with neither,
             the script stops;
  open       am start; with --termux, run-termux.sh on Termux:X11.

With --max-optimization it builds from the presets android-max or termux-max
(ThinLTO, -O3, tuned for the phone's cores) in build-max/ or
build-termux-max/, leaving the everyday build dir and its compile database
alone; the first such build compiles everything.

All of it runs in native Termux. Started in the Fedora container, it connects
adb there first (the port prompt needs this terminal; the connection, made on
the adb server both sides share, stays), then runs itself again through
`native`, which maps the current directory into the rootfs and passes the
arguments as they are.

With --cloud the phone doesn't build: GitHub Actions does
(.github/workflows/build-apk.yml, preset android-ci), and this script, in the
container where gh is, waits for the run of GitHub's main, downloads its
unsigned APK into build-cloud/, then signs it on the phone with the release
key, installs and opens it.

Every run's whole output also goes to logs/buildApk-<preset>-<date>.log (the
newest 20 are kept). --verbose puts Gradle at info (each Maven download is
logged), with every deprecation and whole stack traces.

The modules (2026-10-25, the user's request; one buildApk.py until then):
common, targets, phone, boost, runlog, java, cmakebuild, checks, signing,
cloud, cli and runner. The root's buildApk.py only finds the root and calls
runner.main(); buildapk/build_elf.py compiles it all into buildApk-termux.

Usage: ./buildApk.py [-txcnrlbufpgNasidkve] [-P PORT] [-j N] [-o TEXT]...
Every option has a letter, and the letters combine (-bxl); ./buildApk.py
--usage lists them with examples.
"""

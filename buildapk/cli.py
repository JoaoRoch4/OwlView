"""The command line: every option has a letter, and they combine."""

from __future__ import annotations

import argparse

from .checks import CHECK_JOBS
from .common import MAX_JOBS, MIN_JOBS


USAGE = """\
examples:
  ./buildApk.py                     build, check, sign, install, open the APK
  ./buildApk.py -x                  the same with ThinLTO and -O3 (build-max/)
  ./buildApk.py -bxl                -x, no boost (-b), then follow the log (-l)
  ./buildApk.py -xv                 -x with Gradle at info and the Maven tree
  ./buildApk.py -xn                 build and sign only, no install
  ./buildApk.py -xj2                two jobs at once, compile and checks
  ./buildApk.py -N                  without the checks
  ./buildApk.py -xad                also the ASTs as text and the API docs
  ./buildApk.py -xk                 only the checks, on build-max/ as it is
  ./buildApk.py -xka -o ytdlp       only src/ytdlp.cpp: its checks and AST
  ./buildApk.py -tl                 for Termux:X11, then follow its log
  ./buildApk.py -p                  live QML preview on Termux:X11
  ./buildApk.py -g                  GitHub Actions builds; the phone signs
  ./buildApk.py -u                  undo a boost a dead run left behind
  ./buildApk.py -T                  follow the newest run's log (Ctrl+C)
  ./buildApk.py -xB                 start it in the background, give the
                                    terminal back (-T follows it later)

letters (combine the ones without a value; one with a value goes last, as
-xj2, or alone, as -o ytdlp):
  -t termux   -x max-optimization  -c clean      -n no-install  -r no-run
  -l log      -b no-boost          -u unfreeze   -f force       -p preview
  -g cloud    -P PORT              -N no-check   -a ast         -i ir
  -s asm      -d doc               -j JOBS       -o TEXT        -k check-only
  -v verbose  -e usage             -T tail       -B background
  -L FILE     -h help

the run itself goes on in the background, writing its log, which this
terminal follows (tail -F): Ctrl+C stops the following, not the run.
logs: every run, whole, in logs/buildApk-<preset>-<date>.log (the newest 20);
-v adds logs/maven-<preset>.txt, the Maven libraries as Gradle resolved them.
"""


def make_parser() -> argparse.ArgumentParser:
    """The command line: every option has a letter, and they combine."""
    parser = argparse.ArgumentParser(
        description="Build the APK from the sources, check it and update it "
        "on the phone, or with --termux build the app for Termux:X11.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""\
steps: boost, clean, vcpkg, configure, java, build, maven, lint, sign,
install, open
  java (the APK only): the JDK, Gradle, the Maven repositories and
  libraries of android/build.gradle, and Gradle's settings as they apply.
  maven (-v only): the libraries Gradle resolved, into logs/.
  lint: qmllint (untyped QML fails too), clangd --check, clang-tidy and
  clang-check --analyze on every file (only what changed runs again). A
  finding stops the run before anything is installed; -N skips it. -a, -i,
  -s and -d also write each source's AST as text, LLVM IR and assembly in
  <build>/lint/, and the C++ API by Doxygen in <build>/doc/html/.

./buildApk.py --usage shows examples and every letter.""")
    flag = parser.add_argument
    flag("-t", "--termux", action="store_true",
         help="build for Termux:X11 (preset termux, in build-termux/) and "
         "open it there, instead of the APK")
    flag("-x", "--max-optimization", action="store_true",
         help="build with ThinLTO and -O3 (presets android-max and "
         "termux-max, in build-max/ and build-termux-max/)")
    flag("-c", "--clean", action="store_true",
         help="delete the build dir first, for a full rebuild")
    flag("-n", "--no-install", action="store_true",
         help="stop after signing the APK")
    flag("-r", "--no-run", action="store_true",
         help="don't open the app after installing (or, with --termux, "
         "after building)")
    flag("-l", "--log", action="store_true",
         help="follow the app's log after opening it")
    flag("-b", "--no-boost", action="store_true",
         help="don't freeze the other apps or switch the phone to high "
         "performance while building")
    flag("-u", "--unfreeze", action="store_true",
         help="only undo a boost a dead run left behind")
    flag("-f", "--force", action="store_true",
         help="build even when the phone is hot")
    flag("-p", "--preview", action="store_true",
         help="build for Termux:X11 with live QML preview (preset "
         "termux-preview) and open it under qmlpreview: a saved .qml reloads "
         "in the running app")
    flag("-g", "--cloud", action="store_true",
         help="let GitHub Actions build the APK of GitHub's main "
         "(.github/workflows/build-apk.yml), then sign it here with the "
         "release key and install it: no build on the phone")
    flag("-P", "--port",
         help="wireless debugging port, when Shizuku is down and mDNS finds "
         "nothing")
    flag("-N", "--no-check", action="store_true",
         help="skip the checks (qmllint, clangd, clang-tidy, clang-check) "
         "after the build")
    flag("-a", "--ast", action="store_true",
         help="also write each source's AST as text (<build>/lint/ast/)")
    flag("-i", "--ir", action="store_true",
         help="also write each source's LLVM IR (<build>/lint/ir/)")
    flag("-s", "--asm", action="store_true",
         help="also write each source's assembly (<build>/lint/asm/)")
    flag("-d", "--doc", action="store_true",
         help="also write the C++ API by Doxygen (<build>/doc/html/)")
    flag("-j", "--jobs", type=int, metavar="N",
         help="jobs at once, for the compile and the checks (default: the "
         f"compile by free memory, {MIN_JOBS} to {MAX_JOBS}; the checks "
         f"{CHECK_JOBS})")
    flag("-o", "--only", action="append", default=[], metavar="TEXT",
         help="only the files whose path holds TEXT (src/ytdlp.cpp, or "
         "ytdlp; repeatable): their outputs (-a, -i, -s), and with "
         "--check-only their checks too (qmllint then only if TEXT names "
         "a .qml). A build that installs still checks everything")
    flag("-k", "--check-only", action="store_true",
         help="only the checks and outputs, on the build dir as it is: no "
         "build, no signing, no install")
    flag("-v", "--verbose", action="store_true",
         help="Gradle at info (each Maven download shows), every "
         "deprecation and whole stack traces; then the Maven libraries as "
         "resolved, into logs/")
    flag("-e", "--usage", action="store_true",
         help="show examples and every letter, and stop")
    flag("-B", "--background", "--no-tail", action="store_true",
         help="start the run and give the terminal back at once, without "
         "following its log (./buildApk.py -T follows it later)")
    flag("-L", "--log-file", metavar="FILE",
         help="the run's log there, instead of logs/buildApk-<preset>-<date>"
         ".log")
    flag("-T", "--tail", action="store_true",
         help="follow the newest run's log in logs/ as it grows (tail -F), "
         "e.g. a build running elsewhere; Ctrl+C stops")
    # Added by the container's run when it hands itself to `native`: no
    # questions there (see adb_serial).
    flag("--native-rerun", action="store_true", help=argparse.SUPPRESS)
    # The container's run log, which the native re-run goes on writing.
    flag("--run-log", help=argparse.SUPPRESS)
    return parser

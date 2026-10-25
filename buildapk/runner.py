"""The run: the front in the terminal, the worker in native Termux."""

from __future__ import annotations

import argparse
import os
import shutil
import signal
import subprocess
import sys
import time
import traceback
from pathlib import Path

from .boost import boost, restore_leftover_boost
from .checks import checks_on, lint, pyright_check
from .cli import USAGE, make_parser
from .cloud import cloud_build
from .cmakebuild import build, clean, configure, open_on_x11, vcpkg_install
from .common import (
    Failure, JDK, PREFIX, TERMUX_HOME, native, native_python,
    running_natively, step, worker_command,
)
from .java import (
    VERBOSE_GRADLE, java_report, maven_tree, stop_gradle, uses_gradle,
)
from .phone import (
    adb_serial, check_temperature, follow_log, install_with_adb,
    install_with_rish, notify_no_access, open_app, phone_shell, rish_works,
)
from .runlog import LOGS, follow_file, log_this_run, stop_logging
from .signing import sign
from .targets import (
    APK, APK_DEBUG, APK_MAX, CLOUD, PREVIEW_LOG, TERMUX, TERMUX_LOG, TERMUX_MAX,
    TERMUX_PREVIEW, Target,
)
from .variant import choose


def install_and_open(args: argparse.Namespace, target: Target) -> None:
    """The APK's steps after the build: sign, install, open, log."""
    sign(target)
    if not args.no_install:
        serial = adb_serial(args.port, prompt=not args.native_rerun)
        if serial:
            install_with_adb(serial, target.signed_apk)
        elif rish_works():
            install_with_rish(target.signed_apk)
        else:
            # Not Android's installer: it calls Play Protect.
            notify_no_access("O APK está pronto, mas não dá para instalar.")
            raise Failure(
                "no adb and no Shizuku to install with. Start Shizuku "
                "(then `native --adb` finds the wireless debugging port "
                "by itself) and run again: what is built stays built")
        if not args.no_run:
            with step("open"):
                if not open_app(serial):
                    raise Failure("could not open the app")
        # The front follows it, once the worker is over (see launch).
        if args.log and not args.native_rerun:
            if serial is None:
                raise Failure("--log needs adb")
            follow_log(serial)


def detach_from_terminal() -> None:
    """The worker off the terminal of `native`'s tmux pane: its stdin,
    stdout and stderr to /dev/null (it writes to the run's log alone) and a
    session of its own. In a process group of its own on that terminal it
    was a background job of it, and the first child that touched it (rish,
    2026-10-25) was stopped for good by SIGTTIN; the run stood still for 24
    minutes. Still its own process group: a SIGTERM to it stops ninja and the
    compilers too.

    Started by a front in Termux (Popen's start_new_session) it already
    leads a session of its own, where setsid() and setpgrp() both fail with
    EPERM: until 2026-10-25 that OSError ended every run started natively
    before it wrote a line."""
    devnull = os.open(os.devnull, os.O_RDWR)
    for fd in (0, 1, 2):
        os.dup2(devnull, fd)
    os.close(devnull)
    if os.getsid(0) == os.getpid():
        return  # Its own session and group already.
    try:
        os.setsid()
    except OSError:  # A group leader: off the terminal's stdio anyway.
        try:
            os.setpgrp()
        except OSError:
            pass


def interrupted(_signum: int, _frame: object) -> None:
    """A SIGTERM to the worker: out through the steps' cleanup (unboost)."""
    raise KeyboardInterrupt


def launch(args: argparse.Namespace, target: Target) -> int:
    """The run as the user started it, in the container or in Termux: the
    parts that need this terminal (the adb port prompt) or the container
    (gh, for --cloud), then the worker, in native Termux and a session of
    its own, writing only to the run's log, which this terminal follows
    (tail -F) until the worker ends. Ctrl+C stops the following, not the
    run; --background doesn't follow at all."""
    if not running_natively() and shutil.which("native") is None:
        print("buildApk: `native` is not on PATH (see ~/native-run)",
              file=sys.stderr)
        return 1
    run_log = log_this_run(target, Path(args.log_file) if args.log_file
                           else None)
    print(f"log: {run_log}")
    serial = None
    try:
        pyright_check(args)
        if args.cloud and not running_natively():
            cloud_build()
        if not (args.termux or args.no_install or args.unfreeze or
                args.check_only):
            serial = adb_serial(args.port)
    except Failure as failure:
        print(f"\nbuildApk: {failure}", file=sys.stderr)
        return 1
    stop_logging()
    offset = run_log.stat().st_size
    # The whole run in native Termux: no proot under Python, no `native`
    # round trip per command.
    worker = subprocess.Popen(
        native(*worker_command(), *sys.argv[1:], "--native-rerun",
               "--run-log", str(run_log)),
        stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL, start_new_session=True)
    stop_hint = "./buildApk.py -K stops it"
    if args.background:
        print(f"running in the background: ./buildApk.py -T follows it; "
              f"{stop_hint}")
        return 0
    # Not tail --pid: an exited worker stays a zombie until wait() reaps it,
    # and tail would take it for alive while this waited on tail.
    tail = subprocess.Popen(["tail", "-c", f"+{offset + 1}", "-F",
                             str(run_log)])
    try:
        try:
            code = worker.wait()
        except KeyboardInterrupt:
            # Ctrl+C stops the run (2026-10-25, the user: "não consegui
            # cancelar"; it only stopped the following until then), and this
            # follows it to its end: the boost undone, "interrupted".
            print("\nbuildApk: stopping the run (Ctrl+C again leaves it "
                  "running)", file=sys.stderr, flush=True)
            stop_worker(run_log)
            code = worker.wait()
        time.sleep(1.5)  # tail -F looks once a second: its last lines.
    except KeyboardInterrupt:
        tail.terminate()
        print(f"\nbuildApk: the run goes on in the background: "
              f"./buildApk.py -T follows it again; {stop_hint}",
              file=sys.stderr)
        return 130
    tail.terminate()
    tail.wait()
    if code != 0 and run_log.stat().st_size <= offset:
        print(f"\nbuildApk: the worker ended with code {code} before writing "
              f"a line (run it by hand to see why: {' '.join(worker_command())}"
              f" {' '.join(sys.argv[1:])} --native-rerun)", file=sys.stderr)
    if code == 0 and args.log and not args.no_run:
        try:
            if args.termux:
                follow_file(PREVIEW_LOG if args.preview else TERMUX_LOG)
            elif serial:
                follow_log(serial)
            else:
                print("buildApk: --log needs adb", file=sys.stderr)
        except Failure as failure:
            print(f"\nbuildApk: {failure}", file=sys.stderr)
            return 1
    return code


# Run by Termux's Python (argv[1]: the worker's pid): a SIGTERM to its
# process group, only if that pid is still a worker (a .pid file left by a
# killed run may name a pid reused since). Not the shell's kill: Termux's sh
# is dash, whose kill takes neither "--" nor a negative pid ("Illegal
# number: -"), so the stop the front printed until 2026-10-25 never worked.
KILL_GROUP = """\
import os, signal, sys
pid = int(sys.argv[1])
try:
    with open(f"/proc/{pid}/cmdline", "rb") as cmdline:
        if b"--native-rerun" not in cmdline.read():
            sys.exit(3)
    os.killpg(pid, signal.SIGTERM)
except (OSError, ProcessLookupError):
    sys.exit(3)
"""


def stop_worker(run_log: Path, wait: bool = True) -> bool:
    """A SIGTERM to the worker's process group (its pid, in <log>.pid, is
    the group's: it leads a session of its own), so ninja, the compilers and
    the check tools stop with it; its handler undoes the boost. False when
    there was no worker to stop."""
    pid_file = run_log.with_suffix(".pid")
    for _ in range(50 if wait else 1):  # Written as the worker starts.
        if pid_file.exists():
            break
        time.sleep(0.2)
    try:
        pid = int(pid_file.read_text().strip())
    except (OSError, ValueError):
        return False
    done = subprocess.run(native(native_python(), "-c", KILL_GROUP, str(pid)),
                          stdin=subprocess.DEVNULL, capture_output=True,
                          check=False)
    return done.returncode == 0


def stop_newest() -> int:
    """--stop: the newest run that still has a worker, stopped."""
    for pid_file in sorted(LOGS.glob("buildApk-*.pid"),
                           key=lambda path: path.stat().st_mtime,
                           reverse=True):
        if stop_worker(pid_file.with_suffix(".log"), wait=False):
            print(f"stopping the run of {pid_file.with_suffix('.log')} "
                  "(./buildApk.py -T shows its end)")
            return 0
    print("buildApk: no run going on", file=sys.stderr)
    return 1


def main(root: Path) -> int:
    """Runs the steps from the project's root (the launcher's folder, or the
    ELF's); returns the exit code."""
    # `native` runs jobs in the current directory, seen through the rootfs,
    # and every path here is relative to the root.
    os.chdir(root)
    parser = make_parser()
    args = parser.parse_args()
    if args.usage:
        print(USAGE, end="")
        return 0
    if args.stop:
        return stop_newest()
    if args.tail:
        logs = sorted(LOGS.glob("buildApk-*.log"),
                      key=lambda path: path.stat().st_mtime)
        if not logs:
            parser.error(f"no run log in {LOGS}/ yet")
        follow_file(logs[-1])
        return 0
    args.termux = args.termux or args.preview
    outputs = args.ast or args.ir or args.asm
    # The cloud always builds with maximum optimization (android-ci-max).
    if args.cloud and (args.termux or args.clean or args.check_only):
        parser.error("--cloud builds the APK on GitHub: not with --termux, "
                     "--preview, --clean or --check-only")
    if args.termux and (args.no_install or args.port or args.verbose):
        parser.error("--no-install, --port and --verbose are for the APK, "
                     "not --termux (no Gradle there)")
    if args.cloud and (outputs or args.doc or args.check):
        parser.error("--check, --ast, --ir, --asm and --doc need a build "
                     "here, not --cloud (its own qmllint and clang-tidy run "
                     "there)")
    if args.only and not (args.check_only or outputs):
        parser.error("--only narrows the outputs (--ast, --ir, --asm), and "
                     "with --check-only the checks: alone it would do nothing")
    if args.check_only and args.clean:
        parser.error("--check-only checks the build dir as it is: not --clean")
    if args.check_only and args.no_check and not (outputs or args.doc):
        parser.error("--check-only --no-check without --ast, --ir, --asm or "
                     "--doc has nothing to do")
    if args.jobs is not None and args.jobs < 1:
        parser.error("--jobs takes 1 or more")
    if args.debuggable and (args.termux or args.cloud or
                            args.max_optimization):
        parser.error("--debuggable is the APK's Debug build here: not with "
                     "--termux, --preview, --cloud or --max-optimization")
    if args.background and args.log:
        parser.error("--background gives the terminal back: nothing would "
                     "follow --log there")
    if args.cloud:
        target = CLOUD
    elif args.preview:
        target = TERMUX_PREVIEW
    elif args.termux:
        target = TERMUX_MAX if args.max_optimization else TERMUX
    elif args.debuggable:
        target = APK_DEBUG
    else:
        target = APK_MAX if args.max_optimization else APK
    # Which package to install, open and follow (the app's, or the
    # debuggable APK's beside it).
    choose(target.debuggable)

    if not args.native_rerun:
        return launch(args, target)
    # The run's log first: whatever happens next (the detaching included)
    # is written there, not to the /dev/null the worker's streams go to.
    run_log = log_this_run(target, Path(args.run_log) if args.run_log
                           else None, fresh=not args.run_log)
    try:
        return work(args, target, run_log)
    except SystemExit:
        raise
    except BaseException:  # Into the log: the front only sees the code.
        traceback.print_exc()
        sys.stderr.flush()
        raise


def work(args: argparse.Namespace, target: Target, run_log: Path) -> int:
    """The worker's run, logged in run_log."""
    # Its own process group, so stopping it stops ninja and the compilers
    # too, and a SIGTERM still undoes the boost on the way out.
    detach_from_terminal()
    signal.signal(signal.SIGTERM, interrupted)
    # A job started by `native` has the container's PATH, which natively
    # misses Termux's own folders.
    os.environ["PATH"] = os.pathsep.join(
        [f"{TERMUX_HOME}/.local/bin", f"{TERMUX_HOME}/rish", f"{PREFIX}/bin",
         "/system/bin", os.environ.get("PATH", "")])
    os.environ.setdefault("RISH_APPLICATION_ID", "com.termux")
    if (JDK / "bin/java").exists():
        os.environ["JAVA_HOME"] = str(JDK)
        os.environ["PATH"] = f"{JDK}/bin{os.pathsep}{os.environ['PATH']}"
    else:
        print(f"buildApk: no {JDK} (pkg install openjdk-25): Gradle runs "
              "on Termux's default java", file=sys.stderr)

    pid_file = run_log.with_suffix(".pid")
    pid_file.write_text(f"{os.getpid()}\n")
    if args.verbose:
        os.environ["GRADLE_OPTS"] = " ".join(
            [os.environ.get("GRADLE_OPTS", ""), *VERBOSE_GRADLE]).strip()

    start = time.monotonic()
    try:
        if args.unfreeze:
            restore_leftover_boost(phone_shell())
            return 0
        if args.cloud:
            # Built and downloaded on the container's side (cloud_build).
            if not target.unsigned_apk.exists():
                raise Failure("no cloud APK: run it from the container, "
                              "where gh is")
            install_and_open(args, target)
            print(f"\nDone in {time.monotonic() - start:.0f} s.")
            return 0
        check_temperature(args.force)
        if args.check_only:
            # Boosted too: the checks compile every file again.
            with boost(not args.no_boost):
                if uses_gradle(target) and checks_on(args):
                    stop_gradle(target)
                lint(args, target)
            print(f"\nDone in {time.monotonic() - start:.0f} s.")
            return 0
        with boost(not args.no_boost):
            clean(target, args.clean)
            vcpkg_install(target)
            configure(target)
            if uses_gradle(target):
                java_report(target, args.verbose)
            build(target, args.jobs)
            if args.verbose and uses_gradle(target):
                maven_tree(target)
            # Still boosted: the checks compile every file again, with the
            # memory Gradle's daemon held.
            if uses_gradle(target) and checks_on(args):
                stop_gradle(target)
            lint(args, target)
        if args.termux:
            if not args.no_run:
                open_on_x11(args.preview)
                if args.log and not args.native_rerun:
                    follow_file(PREVIEW_LOG if args.preview else TERMUX_LOG)
        else:
            install_and_open(args, target)
    except Failure as failure:
        print(f"\nbuildApk: {failure}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\nbuildApk: interrupted", file=sys.stderr)
        return 130
    finally:
        pid_file.unlink(missing_ok=True)
    print(f"\nDone in {time.monotonic() - start:.0f} s.")
    return 0

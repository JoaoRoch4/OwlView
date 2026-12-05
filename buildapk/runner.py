"""The run's entry: the command line, then the front or the worker."""

from __future__ import annotations

import os
import subprocess
import sys
import traceback
from pathlib import Path

from .cli import USAGE, CommandLine
from .common import load_pc_environment, on_windows, script_python
from .front import Front
from .layout import BuildLayout
from .runlog import LOGS, RunLog
from .stop import RunStopper
from .variant import choose
from .worker import Worker


def main(root: Path) -> int:
    """Runs the steps from the project's root (the launcher's folder, or the
    ELF's); returns the exit code."""
    # `native` runs jobs in the current directory, seen through the rootfs,
    # and every path here is relative to the root.
    os.chdir(root)
    # CMake takes the source folder from PWD when it names the same folder
    # (the shell's, through ~/fedora or ~/projects): one build folder
    # configured through two of them configured again and rebuilt it all
    # (2026-11-20). The real path (root's) for every tool.
    os.environ["PWD"] = str(root)
    load_pc_environment()
    line = CommandLine()
    args = line.args
    if args.usage:
        print(USAGE, end="")
        return 0
    # The build dirs of the layout before 2026-12-03 moved into build/
    # (once; each is configured again by its next build).
    for moved in BuildLayout().migrate():
        print(f"build layout: {moved}")
    if args.elf or args.exe:
        # buildApk itself compiled: build_elf.py, then build_exe.py.
        scripts = [name for name, wanted in (("build_elf.py", args.elf),
                                             ("build_exe.py", args.exe))
                   if wanted]
        for script in scripts:
            code = subprocess.call([script_python(), f"buildapk/{script}",
                                    *(["--clean"] if args.clean else [])])
            if code != 0:
                return code
        return 0
    if on_windows():
        print("buildApk: this is Windows. It builds on the phone (Termux) or "
              "on the Linux PC (presets pc-*, which are Linux's: host "
              "x64-linux, Qt's gcc_64); there are no Windows presets yet. "
              "Boot Fedora, or use --cloud from Linux or the phone.",
              file=sys.stderr)
        return 2
    if args.stop:
        return RunStopper.stop_newest()
    if args.tail:
        newest = RunLog.newest()
        if newest is None:
            line.error(f"no run log in {LOGS}/ yet")
            return 2
        RunLog.follow(newest, colored=True)
        return 0
    line.check()
    targets = line.targets()
    target = targets[0]
    # Which package to install, open and follow (the app's, or a
    # debuggable APK's beside it); with --all the worker sets each in turn.
    choose(target.variant)

    if not args.native_rerun:
        return Front(args, targets).launch()
    # The run's log first: whatever happens next (the detaching included)
    # is written there, not to the /dev/null the worker's streams go to.
    run_log = RunLog.start(target, Path(args.run_log) if args.run_log
                           else None, fresh=not args.run_log)
    try:
        return Worker(args, targets, run_log).run()
    except SystemExit:
        raise
    except BaseException:  # Into the log: the front only sees the code.
        traceback.print_exc()
        sys.stderr.flush()
        raise

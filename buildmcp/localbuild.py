"""Local builds through ./buildApk.py: its options checked by its own
parser, one run at a time, started in the background (-B) and read from
its log."""

from __future__ import annotations

import os
import re
import subprocess
import sys
import time
from pathlib import Path

from . import ccache, phone
from .repo import LOGS, ROOT, BuildError, run, strip_ansi

# Letters that would hang or block a call that must return: following a
# log (-l, -T), the live preview (-p), the usage and help (-e, -h), and the
# ones this module adds or runs itself (-B, -K). -L, -o and -P take a value.
REFUSED = set("lTpehBKLoP")
FLAGS = re.compile(r"^[A-Za-z]+(j\d+)?$")

VALIDATE = """\
import sys
sys.path.insert(0, sys.argv[1])
from buildapk.cli import CommandLine
line = CommandLine(sys.argv[2:])
line.check()
print(" ".join(target.preset for target in line.targets()))
"""


def letters(flags: str) -> str:
    """flags without a leading dash and without the -j value."""
    return re.sub(r"j\d+$", "", flags.lstrip("-"))


def validate(flags: str, port: int | None = None) -> list[str]:
    """The presets flags build, or BuildError with buildApk's own message:
    its parser (buildapk/cli.py) decides, never a copy of its rules."""
    flags = flags.lstrip("-")
    if not FLAGS.match(flags):
        raise BuildError(f"flags must be letters, optionally ending in jN "
                         f"(got {flags!r}); see ./buildApk.py --usage")
    refused = sorted(set(letters(flags)) & REFUSED)
    if refused:
        raise BuildError(f"not through this tool: -{''.join(refused)} "
                         "(-l/-T follow a log, -p is interactive, -B/-K are "
                         "added here, -P goes in `port`)")
    argv = [f"-{flags}", "-B"] + (["-P", str(port)] if port else [])
    # This server's own Python (uv's 3.15), not `python3`, the system's 3.14
    # (the user, 2026-12-03: "usa o python do uv que só python").
    result = run([sys.executable, "-c", VALIDATE, str(ROOT), *argv],
                 timeout=60)
    if not result.ok:
        message = result.out.splitlines()[-1] if result.out else "?"
        raise BuildError(f"buildApk.py refuses -{flags}: {message}")
    return result.out.split()


def is_heavy(flags: str) -> bool:
    """True unless the run only fetches from the cloud (-g: download,
    sign, install)."""
    return "g" not in letters(flags)


def live_runs() -> list[dict[str, object]]:
    """The runs whose worker is alive: `logs/buildApk-*.pid` names it, and
    its /proc cmdline still has --native-rerun (a pid file left by a killed
    run may name a reused pid). The proot sees Termux's processes."""
    found: list[dict[str, object]] = []
    for pid_file in LOGS.glob("buildApk-*.pid"):
        try:
            pid = int(pid_file.read_text().strip())
            cmdline = Path(f"/proc/{pid}/cmdline").read_bytes()
        except (OSError, ValueError):
            continue
        if b"--native-rerun" in cmdline:
            found.append({"pid": pid,
                          "log": str(pid_file.with_suffix(".log"))})
    return found


def newest_log() -> Path | None:
    """The newest run log."""
    logs = sorted(LOGS.glob("buildApk-*.log"),
                  key=lambda path: path.stat().st_mtime)
    return logs[-1] if logs else None


def start(flags: str, port: int | None, confirm_free_memory: bool,
          ignore_heat: bool) -> dict[str, object]:
    """Starts ./buildApk.py -<flags>B and returns once it runs in the
    background."""
    flags = flags.lstrip("-")
    if "M" in letters(flags) and not confirm_free_memory:
        raise BuildError("-M closes the user's background apps "
                         "(FreeMemory.py): ask the user first (music may be "
                         "playing), then pass confirm_free_memory=true")
    presets = validate(flags, port)
    running = live_runs()
    if running:
        raise BuildError(f"a build is already running ({running[0]['log']}): "
                         "one heavy job at a time; local_build_status reads "
                         "it, local_build_stop stops it")
    warnings: list[str] = []
    if is_heavy(flags):
        state = phone.state()
        if not state.heavy_ok():
            if not ignore_heat:
                raise BuildError("not now: " + "; ".join(state.problems) +
                                 ". Propose it for later, or the cloud "
                                 "(cloud_dispatch); ignore_heat=true only "
                                 "when the user says so")
            warnings += state.problems
        try:
            ccache.save_baseline()
        except BuildError as error:
            warnings.append(f"no ccache baseline: {error}")
    before = time.time()
    LOGS.mkdir(exist_ok=True)
    front_log = LOGS / "buildmcp-front.log"
    # -B apart: glued, "-xj2B" would make "2B" the -j value.
    argv = ["./buildApk.py", f"-{flags}", "-B"] + (
        ["-P", str(port)] if port else [])
    with open(front_log, "w", encoding="utf-8") as out:
        # Its own session: the run outlives this server, and nothing of it
        # reads the MCP connection on stdin.
        front = subprocess.Popen(argv, cwd=ROOT, stdin=subprocess.DEVNULL,
                                 stdout=out, stderr=subprocess.STDOUT,
                                 start_new_session=True,
                                 env=os.environ.copy())
        try:
            code = front.wait(timeout=180)
        except subprocess.TimeoutExpired:
            code = None
    said = strip_ansi(front_log.read_text(errors="replace"))[-1500:]
    if code not in (0, None):
        raise BuildError(f"./buildApk.py -{flags} -B exited {code}: {said}")
    log = newest_log()
    return {"started": " ".join(argv), "presets": presets,
            "log": str(log) if log and log.stat().st_mtime >= before - 5
            else None,
            "front_output": said.strip(), "warnings": warnings,
            "next": "local_build_status to follow it; ccache_check after it "
                    "ends shows this build's own hits"}


def status(lines: int = 40) -> dict[str, object]:
    """The newest run: alive or not, and its log's last lines."""
    log = newest_log()
    if log is None:
        return {"running": [], "log": None}
    text = strip_ansi(log.read_text(errors="replace")).splitlines()
    return {"running": live_runs(), "log": str(log),
            "modified": time.strftime("%Y-%m-%d %H:%M:%S",
                                      time.localtime(log.stat().st_mtime)),
            "tail": text[-max(1, min(lines, 400)):]}


def stop() -> str:
    """./buildApk.py -K: the newest live run stopped, its boost undone."""
    result = run(["./buildApk.py", "-K"], timeout=120)
    return strip_ansi(result.out) or f"exit {result.code}"

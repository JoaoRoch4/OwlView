"""Local builds, read only: the maestro (`native maestro B …`) writes the
same `logs/buildApk-<preset>-<date>.log` and `<log>.pid` the old buildApk.py
did, so these read its runs. Starting and stopping a build left this server
with buildApk.py (2026-12-05, moved to `~/projects/archive/Legacy/`; the
user chose "Tirar só o build local")."""

from __future__ import annotations

import time
from pathlib import Path

from .repo import LOGS, strip_ansi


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

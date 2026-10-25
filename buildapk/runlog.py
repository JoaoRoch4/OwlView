"""Each run's log: everything printed also goes to logs/."""

from __future__ import annotations

import io
import sys
import time
from pathlib import Path
from typing import TextIO

from .common import stream
from .targets import Target


LOGS = Path("logs")  # One file per run (gitignored), the newest RUN_LOGS kept.


RUN_LOGS = 20


_logging: dict[str, TextIO] = {}  # The run log and the streams before it.


def stop_logging() -> None:
    """Back to the plain streams; the run log closed (the worker goes on)."""
    if "log" not in _logging:
        return
    sys.stdout.flush()
    sys.stderr.flush()
    sys.stdout, sys.stderr = _logging["stdout"], _logging["stderr"]
    _logging.pop("log").close()


class Tee(io.TextIOBase):
    """A text stream that also goes to a log file."""

    def __init__(self, stream_: TextIO, log: TextIO) -> None:
        super().__init__()
        self._stream = stream_
        self._log = log

    def write(self, s: str) -> int:
        self._log.write(s)
        return self._stream.write(s)

    def flush(self) -> None:
        self._log.flush()
        self._stream.flush()

    def isatty(self) -> bool:
        return self._stream.isatty()


def log_this_run(target: Target, path: Path | None = None,
                 fresh: bool = True) -> Path:
    """Everything this run prints, also into its log (logs/, or --log-file);
    old ones go. The front (see launch) starts the file and the worker,
    handed its path (--run-log), goes on in it: one log per run."""
    LOGS.mkdir(exist_ok=True)
    if path is None:
        stamp = time.strftime("%Y%m%d-%H%M%S")
        path = LOGS / f"buildApk-{target.preset}-{stamp}.log"
    path.parent.mkdir(parents=True, exist_ok=True)
    log = path.open("w" if fresh else "a", encoding="utf-8", errors="replace")
    _logging.update(log=log, stdout=sys.stdout, stderr=sys.stderr)
    sys.stdout = Tee(sys.stdout, log)
    sys.stderr = Tee(sys.stderr, log)
    runs = sorted(LOGS.glob("buildApk-*.log"), key=lambda p: p.stat().st_mtime)
    for old in runs[:-RUN_LOGS]:
        old.unlink(missing_ok=True)
    return path


def follow_file(path: Path) -> None:
    """A log file as it grows, until Ctrl+C."""
    print(f"\n==> {path}; Ctrl+C to stop", flush=True)
    try:
        stream(["tail", "-n", "+1", "-F", str(path)])
    except KeyboardInterrupt:
        print()

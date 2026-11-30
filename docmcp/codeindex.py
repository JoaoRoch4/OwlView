"""The code index (codeindex/): where its database is, whether it lags the
code, and running it when that is cheap. The first index is made by hand
(`codeindex index`); after that docmcp brings it up to date before it
answers, unless that would be slow or get in the way."""

from __future__ import annotations

import sqlite3
import time
from contextlib import closing
from pathlib import Path

from . import repo
from .repo import ROOT, DocError
from .sqlindex import connect

DB = ROOT / ".cache" / "codeindex" / "index.db"
LOGS = ROOT / "logs"
MAX_DIRTY = 20  # More than this, and the run is left to the person.
WIDE = 1000  # What a header almost every unit includes counts as.
BUILD_QUIET = 10 * 60  # A build log untouched this long is left behind.


class Skipped(Exception):
    """Why the index was left as it is: the server answers from it."""


def binary() -> Path | None:
    """The built codeindex of this side (Termux's on the phone), if any."""
    folder = "build-termux" if repo.on_phone() else "build"
    path = ROOT / "codeindex" / folder / "codeindex"
    return path if path.is_file() else None


def indexed_at() -> float | None:
    """When the database last changed (its WAL counts), None without one."""
    if not DB.is_file():
        return None
    wal = DB.with_name(DB.name + "-wal")
    return max(path.stat().st_mtime for path in (DB, wal) if path.exists())


def changed() -> list[str]:
    """The tracked files of src/ newer than the database (all of them when
    there is none); a tracked file gone from the disk counts."""
    stamp = indexed_at()
    out: list[str] = []
    for path in repo.tracked("src/*"):
        try:
            newer = stamp is None or (ROOT / path).stat().st_mtime > stamp
        except FileNotFoundError:
            newer = True
        if newer:
            out.append(path)
    return out


def why_stale() -> str | None:
    """None when the database is newer than every file of src/, else why."""
    if not DB.is_file():
        return "no index yet"
    count = len(changed())
    if not count:
        return None
    return f"{count} file{'s' if count != 1 else ''} changed since the index"


def wide_headers() -> set[str]:
    """The headers at least three units in four include (by the database):
    a change to one rereads nearly everything."""
    try:
        with closing(connect(DB)) as conn:
            units = conn.execute(
                'SELECT COUNT(DISTINCT tu) FROM "include"').fetchone()[0]
            counts = conn.execute(
                'SELECT header, COUNT(DISTINCT tu) FROM "include"'
                " GROUP BY header").fetchall()
    except (FileNotFoundError, sqlite3.Error):
        return set()
    return {str(header) for header, count in counts
            if units and int(count) * 4 >= int(units) * 3}


def dirty_count() -> int:
    """How many files of src/ changed since the index, WIDE when one is a
    header almost every unit includes."""
    found = changed()
    wide = wide_headers()
    return WIDE if any(path in wide for path in found) else len(found)


def build_running(now: float | None = None) -> bool:
    """True while a local build writes its log: one changed in the last
    BUILD_QUIET seconds whose end has no `Done in`, `interrupted` or
    `failed`."""
    now = time.time() if now is None else now
    for log in LOGS.glob("buildApk-*.log"):
        try:
            if now - log.stat().st_mtime > BUILD_QUIET:
                continue
            with log.open("rb") as file:
                size = file.seek(0, 2)
                file.seek(max(0, size - 65536))
                tail = file.read().decode("utf-8", "replace")
        except OSError:
            continue
        if not any(mark in tail
                   for mark in ("Done in", "interrupted", "failed")):
            return True
    return False


def ensure() -> str | None:
    """Brings the index up to date when it lags: None when it didn't,
    else why it did. Raises Skipped when it won't (no database yet, no
    binary, too many files, a build running) and DocError when the run
    failed."""
    if not DB.is_file():
        raise Skipped("no index yet: run codeindex index")
    reason = why_stale()
    if reason is None:
        return None
    found = binary()
    if found is None:
        raise Skipped(f"stale ({reason}): codeindex not built")
    dirty = dirty_count()
    if dirty > MAX_DIRTY:
        raise Skipped(f"stale: {dirty} files dirty, run codeindex index")
    if build_running():
        raise Skipped("stale: a build is running")
    if repo.on_phone():
        # Termux sees the working folder, not the container's paths.
        cmd = ["native", str(found.relative_to(ROOT)), "index"]
    else:
        cmd = [str(found), "index"]
    done = repo.run(cmd, timeout=900, cwd=ROOT)
    if not done.ok:
        last = done.out.strip().splitlines()[-3:]
        raise DocError(f"codeindex index failed (exit {done.code}): "
                       + " / ".join(last))
    return reason

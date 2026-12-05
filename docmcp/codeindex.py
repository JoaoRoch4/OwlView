"""The code index (codeindex/): where its database is, whether it lags the
code, and running it when that is cheap. The first index is made by hand
(`codeindex index`); after that docmcp brings it up to date before it
answers, unless that would be slow or get in the way: what decides is the
reading a run would do (the units of what changed, a header's includers
among them, at the time the last run took for each), not how many files
changed."""

from __future__ import annotations

import sqlite3
import statistics
import time
from contextlib import closing
from dataclasses import dataclass
from pathlib import Path

from . import repo
from .repo import ROOT, DocError
from .sqlindex import connect

DB = ROOT / ".cache" / "codeindex" / "index.db"
LOGS = ROOT / "logs"
# More reading than this, and the run is left to the person.
MAX_UNITS = 20
MAX_SECONDS = 120.0  # Of reading, one unit after another, by parse_ms.
SOURCES = {".c", ".cc", ".cpp", ".cxx"}
BUILD_QUIET = 10 * 60  # A build log untouched this long is left behind.


class Skipped(Exception):
    """Why the index was left as it is: the server answers from it."""


@dataclass(frozen=True)
class Reread:
    """What a run would read again for what changed."""

    units: list[str]  # Sorted.
    seconds: float  # What the last run took to read them, one by one.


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


def reread() -> Reread:
    """The units a run would read again, by the database: each changed
    source still on the disk, and every unit that includes a changed
    header. A unit never read costs the median of the known ones; a
    removed file or a header no unit includes, nothing."""
    parse_ms: dict[str, int] = {}
    includers: dict[str, set[str]] = {}
    try:
        with closing(connect(DB)) as conn:
            for path, ms in conn.execute(
                    "SELECT path, parse_ms FROM file WHERE kind = 'source'"):
                parse_ms[str(path)] = int(ms)
            for unit, header in conn.execute(
                    'SELECT tu, header FROM "include"'):
                includers.setdefault(str(header), set()).add(str(unit))
    except (FileNotFoundError, sqlite3.Error):
        pass
    units: set[str] = set()
    for path in changed():
        units |= includers.get(path, set())
        if Path(path).suffix in SOURCES and (ROOT / path).exists():
            units.add(path)
    known = [ms for ms in parse_ms.values() if ms > 0]
    typical = statistics.median(known) if known else 0
    total = sum(parse_ms.get(unit, typical) for unit in units)
    return Reread(sorted(units), total / 1000)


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
    binary, too much to read again, a build running) and DocError when
    the run failed."""
    if not DB.is_file():
        raise Skipped("no index yet: run codeindex index")
    reason = why_stale()
    if reason is None:
        return None
    found = binary()
    if found is None:
        raise Skipped(f"stale ({reason}): codeindex not built")
    cost = reread()
    if len(cost.units) > MAX_UNITS or cost.seconds > MAX_SECONDS:
        raise Skipped(f"stale: {len(cost.units)} units to reread (about "
                      f"{cost.seconds:.0f} s), run codeindex index")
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

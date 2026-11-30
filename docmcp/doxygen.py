"""Doxygen's XML of the code, kept fresh in .cache/docmcp/.

The project's Doxyfile is the source: an overlay includes it and changes
only what an index needs (XML instead of HTML, no graphs), so whatever the
Doxyfile says about INPUT, macros or patterns holds here too."""

from __future__ import annotations

import json
import shutil
import threading
import time
from dataclasses import asdict, dataclass
from pathlib import Path

from .repo import CACHE, ROOT, DocError, on_phone, run

XML = CACHE / "xml"
STAMP = CACHE / "stamp.json"
NEW = CACHE / "new"
OVERLAY = CACHE / "Doxyfile"

TERMUX = "/data/data/com.termux/files/usr"
TERMUX_HOME = "/data/data/com.termux/files/home"

_lock = threading.Lock()


@dataclass(frozen=True)
class Stamp:
    """What the index in .cache/docmcp/xml was made from."""

    inputs: int  # How many input files there were.
    newest: float  # The newest one's mtime.
    made: float  # When the index was made.
    seconds: float  # How long Doxygen took.
    doxygen: str  # Which Doxygen, and where it ran.
    warnings: int  # Lines in Doxygen's warning log.


def inputs() -> list[Path]:
    """What the index depends on: the code Doxygen reads (tracked and new
    files, as the Doxyfile's INPUT says: src/ and the class diagram), and
    the Doxyfile."""
    found = run(["git", "ls-files", "-co", "--exclude-standard", "--",
                 "src", "Doxyfile", "docs/class-diagram.md"])
    if not found.ok:
        raise DocError(f"git ls-files failed: {found.out.strip()}")
    return [ROOT / name for name in found.out.split()]


def read_stamp() -> Stamp | None:
    """The stamp of the index there is, if any."""
    try:
        return Stamp(**json.loads(STAMP.read_text("utf-8")))
    except (OSError, ValueError, TypeError):
        return None


def why_stale() -> str | None:
    """None when the index is current; otherwise why it is not."""
    stamp = read_stamp()
    if stamp is None or not (XML / "index.xml").exists():
        return "no index yet"
    files = [path for path in inputs() if path.exists()]
    if len(files) != stamp.inputs:
        return f"{len(files)} input files, the index had {stamp.inputs}"
    newest = max((path.stat().st_mtime for path in files), default=0.0)
    # src/ itself changes when a file is added or removed.
    newest = max(newest, (ROOT / "src").stat().st_mtime)
    if newest > stamp.made:
        return "a source changed after the index was made"
    return None


def overlay() -> str:
    """The Doxyfile that includes the project's and asks for XML only."""
    out = NEW.relative_to(ROOT)
    return "\n".join([
        "@INCLUDE = Doxyfile",
        f"OUTPUT_DIRECTORY = {out}",
        "GENERATE_HTML = NO",
        "GENERATE_XML = YES",
        "XML_PROGRAMLISTING = NO",
        "HAVE_DOT = NO",
        "SOURCE_BROWSER = NO",
        "GENERATE_TAGFILE =",
        "HTML_EXTRA_FILES =",
        f"WARN_LOGFILE = {out}/warnings.txt",
        "QUIET = YES",
        "",
    ])


def doxygen_cmd(native: bool) -> list[str]:
    """Doxygen on the overlay: Termux's (native, a few seconds) or the
    container's (the proot traces every syscall: over a minute)."""
    config = str(OVERLAY.relative_to(ROOT))
    if native:
        return ["native", "env", "-i", f"PREFIX={TERMUX}",
                f"HOME={TERMUX_HOME}", f"PATH={TERMUX}/bin:/system/bin",
                "sh", "-c", f'doxygen --version && doxygen "{config}"']
    return ["sh", "-c", f'doxygen --version && doxygen "{config}"']


def generate() -> Stamp:
    """Makes the index again, into a new folder that replaces the old one
    only when Doxygen finished (an interrupted run leaves the old index)."""
    CACHE.mkdir(parents=True, exist_ok=True)
    shutil.rmtree(NEW, ignore_errors=True)
    NEW.mkdir()
    OVERLAY.write_text(overlay(), "utf-8")
    files = [path for path in inputs() if path.exists()]
    started = time.time()
    attempts = [True, False] if on_phone() else [False]
    failures: list[str] = []
    for native in attempts:
        done = run(doxygen_cmd(native), timeout=300 if native else 900)
        if done.ok and (NEW / "xml" / "index.xml").exists():
            version = done.out.strip().splitlines()[0] if done.out else "?"
            where = "Termux" if native else "container"
            break
        failures.append(f"{'native' if native else 'container'}: "
                        f"{done.out.strip()[-500:]}")
    else:
        raise DocError("Doxygen failed: " + " | ".join(failures))
    warnings = NEW / "warnings.txt"
    count = len(warnings.read_text("utf-8", "replace").splitlines()) \
        if warnings.exists() else 0
    shutil.rmtree(XML, ignore_errors=True)
    (NEW / "xml").rename(XML)
    if warnings.exists():
        warnings.replace(CACHE / "warnings.txt")
    shutil.rmtree(NEW, ignore_errors=True)
    newest = max((path.stat().st_mtime for path in files), default=0.0)
    stamp = Stamp(len(files), newest, time.time(),
                  round(time.time() - started, 1),
                  f"{version} ({where})", count)
    STAMP.write_text(json.dumps(asdict(stamp)), "utf-8")
    return stamp


def ensure(force: bool = False) -> tuple[Stamp, str | None]:
    """A current index: made again when a source changed (or force). The
    second value says why it was made again (None: it was current)."""
    with _lock:
        reason = "asked to" if force else why_stale()
        if reason is None:
            stamp = read_stamp()
            assert stamp is not None
            return stamp, None
        return generate(), reason


def warnings() -> list[str]:
    """The last run's warning lines, paths from the root."""
    path = CACHE / "warnings.txt"
    if not path.exists():
        return []
    prefix = f"{ROOT}/"
    return [line.replace(prefix, "") for line in
            path.read_text("utf-8", "replace").splitlines() if line.strip()]

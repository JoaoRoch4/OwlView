#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Where the app's threads spend their time inside Kotlin and Android.

perf and simpleperf see the C++; the Kotlin is ART's own to watch (the user,
2026-12-23: "Faz um perf no Kotlin que a gente só fez em C++"). Reads the
method traces of `am profile` (dual clock, streamed or not) and says, for
each thread, the calls it made into Kotlin or Android, how long each took by
the wall and by the processor, and what the time went into. Much wall and
little processor is a wait: another process has yet to answer.

    arttrace.py <trace>...        a report of each on stdout
"""

from __future__ import annotations

import re
import struct
import sys
from collections.abc import Iterator
from dataclasses import dataclass, field
from pathlib import Path

MAGIC = 0x574F4C53  # "SLOW"
STREAMED = 0xF0
DUAL_CLOCK = 3  # The version whose records carry both clocks.
HEADER = struct.Struct("<IHHQH")
RECORD = struct.Struct("<HIII")  # Thread, method and action, CPU, wall (us).

APP = "com.rocha.owlview."
MAIN = "main"  # Android's.
QT = "qtMainLoopThread"  # The GUI's: what blocks it blocks every touch.
# Under every call of a thread: its own start, not a call the app made.
BASE = re.compile(
    r"java\.lang\.Thread\.run|java\.util\.concurrent\."
    r"|org\.qtproject\.qt\.android\.\S*(QtThread|startQtApplication"
    r"|startQtNativeApplication|waitForServiceSetup|startApplication\$)"
    # The Runnables they start in: one whose child is a call has it above.
    r"|org\.qtproject\.qt\.android\.QtNative\$\$ExternalSyntheticLambda\d+"
    r"\.run")
DISPATCH = "android.os.Handler.dispatchMessage"
FRAME_US = 16_667  # A message of the main thread longer than this drops one.
ROWS = 14


class TraceError(ValueError):
    """The file isn't a trace this reads."""


@dataclass
class Trace:
    threads: dict[int, str] = field(default_factory=dict)
    methods: dict[int, str] = field(default_factory=dict)
    records: bytes | list[tuple[int, int, int, int]] = b""
    record_size: int = RECORD.size

    def events(self) -> Iterator[tuple[int, int, int, int]]:
        """Thread, method | action, CPU and wall microseconds."""
        if isinstance(self.records, list):
            yield from self.records
            return
        for at in range(0, len(self.records) - self.record_size + 1,
                        self.record_size):
            yield RECORD.unpack_from(self.records, at)


def _add_method(trace: Trace, line: str) -> None:
    parts = line.split("\t")
    if len(parts) >= 3:
        trace.methods[int(parts[0], 16)] = f"{parts[1]}.{parts[2]}"


def _add_summary(trace: Trace, text: str) -> None:
    section = ""
    for line in text.splitlines():
        if line.startswith("*"):
            section = line
        elif section == "*threads":
            number, _, name = line.partition("\t")
            trace.threads[int(number)] = name
        elif section == "*methods":
            _add_method(trace, line)


def _header(data: bytes, at: int) -> tuple[int, int, int]:
    """The version, where the data starts, and a record's size."""
    if len(data) < at + 32:
        raise TraceError("cut before its header")
    magic, version, offset, _, size = HEADER.unpack_from(data, at)
    if magic != MAGIC:
        raise TraceError(f"not a trace: magic {magic:#x}")
    if version & 0x0F != DUAL_CLOCK:
        raise TraceError(f"version {version:#x}, not the dual clock's "
                         f"(--profiler-output-version 1, --clock-type dual)")
    if size < RECORD.size:
        raise TraceError(f"records of {size} bytes")
    return version, at + offset, size


def _streamed(data: bytes, at: int, size: int) -> Trace:
    trace = Trace(record_size=size)
    records: list[tuple[int, int, int, int]] = []
    while at + 3 <= len(data):
        (thread,) = struct.unpack_from("<H", data, at)
        if thread:
            if at + size > len(data):
                break  # Cut in the middle of a record: the app ended.
            records.append(RECORD.unpack_from(data, at))
            at += size
            continue
        kind = data[at + 2]
        at += 3
        if kind == 1:  # A method.
            (length,) = struct.unpack_from("<H", data, at)
            _add_method(trace, data[at + 2:at + 2 + length].decode().strip())
            at += 2 + length
        elif kind == 2:  # A thread.
            number, length = struct.unpack_from("<HH", data, at)
            trace.threads[number] = data[at + 4:at + 4 + length].decode()
            at += 4 + length
        elif kind == 3:  # The summary: the last of it.
            _add_summary(trace, data[at + 4:].decode(errors="replace"))
            break
        else:
            raise TraceError(f"an item of kind {kind} at {at}")
    trace.records = records
    return trace


def read(data: bytes) -> Trace:
    if data[:4] == struct.pack("<I", MAGIC):
        version, start, size = _header(data, 0)
        if version & STREAMED != STREAMED:
            raise TraceError("a header with no summary before it")
        return _streamed(data, start, size)
    end = data.find(b"*end\n")
    if end < 0:
        raise TraceError("no summary: the trace wasn't finished")
    end += len(b"*end\n")
    _, start, size = _header(data, end)
    trace = Trace(records=data[start:], record_size=size)
    _add_summary(trace, data[:end].decode(errors="replace"))
    return trace


@dataclass
class Call:
    """One call, and the path most of its time went down."""
    name: str
    wall: int
    cpu: int
    began: int
    path: tuple[str, ...] = ()


@dataclass
class _Open:
    name: str
    wall: int
    cpu: int
    heaviest: int = 0
    path: tuple[str, ...] = ()


def calls(trace: Trace) -> Iterator[tuple[int, Call, tuple[str, ...]]]:
    """Each call as it ends: its thread, itself, the names above it."""
    stacks: dict[int, list[_Open]] = {}
    last: dict[int, tuple[int, int]] = {}

    def close(thread: int, cpu: int, wall: int
              ) -> tuple[int, Call, tuple[str, ...]]:
        stack = stacks[thread]
        done = stack.pop()
        took = wall - done.wall
        path = (done.name, *done.path)
        if stack and took > stack[-1].heaviest:
            stack[-1].heaviest, stack[-1].path = took, path
        # Down only while a child holds most of the call.
        call = Call(done.name, took, cpu - done.cpu, done.wall, done.path)
        return thread, call, tuple(frame.name for frame in stack)

    for thread, packed, cpu, wall in trace.events():
        stack = stacks.setdefault(thread, [])
        name = trace.methods.get(packed & ~3, f"{packed & ~3:#x}")
        last[thread] = (cpu, wall)
        if packed & 3 == 0:
            stack.append(_Open(name, wall, cpu))
        elif any(frame.name == name for frame in stack):
            # Frames an exception left open close with the one below them.
            while stack[-1].name != name:
                yield close(thread, cpu, wall)
            yield close(thread, cpu, wall)
        # Else it was entered before the trace began.
    for thread, stack in stacks.items():
        while stack:
            yield close(thread, *last[thread])


@dataclass
class Row:
    times: int = 0
    wall: int = 0
    cpu: int = 0
    worst: int = 0
    path: tuple[str, ...] = ()

    def add(self, call: Call) -> None:
        self.times += 1
        self.wall += call.wall
        self.cpu += call.cpu
        if call.wall >= self.worst:
            self.worst, self.path = call.wall, call.path


def short(name: str) -> str:
    """The class without its package, and the method."""
    parts = name.split(".")
    return ".".join(parts[-2:])


def waits_in(path: tuple[str, ...]) -> str:
    """The end of a path, enough of it to know the service asked."""
    known = [short(name) for name in path
             if not name.startswith(("java.lang.reflect", "kotlin."))]
    kept = known if len(known) <= 5 else [*known[:2], "…", *known[-3:]]
    return " > ".join(kept)


def milliseconds(us: int) -> str:
    return f"{us / 1000:.1f}"


def _table(title: str, rows: dict[str, Row]) -> list[str]:
    if not rows:
        return []
    lines = ["", f"  {title}",
             "    times  total ms  worst ms    cpu ms  call > where its worst went"]
    for name, row in sorted(rows.items(), key=lambda r: -r[1].wall)[:ROWS]:
        lines.append(f"    {row.times:5}  {milliseconds(row.wall):>8}  "
                     f"{milliseconds(row.worst):>8}  "
                     f"{milliseconds(row.cpu):>8}  {short(name)}"
                     + (f" > {waits_in(row.path)}" if row.path else ""))
    if len(rows) > ROWS:
        lines.append(f"    … and {len(rows) - ROWS} more")
    return lines


def report(trace: Trace, title: str) -> str:
    # The app's Kotlin on every thread; on Qt's, every call into Java.
    kotlin: dict[int, dict[str, Row]] = {}
    from_qt: dict[str, Row] = {}
    messages: list[Call] = []
    first = last = 0
    for thread, _, _, wall in trace.events():
        first = first or wall
        last = max(last, wall)
    for thread, call, above in calls(trace):
        name = trace.threads.get(thread, str(thread))
        if call.name.startswith(APP) and not any(
                frame.startswith(APP) for frame in above):
            kotlin.setdefault(thread, {}).setdefault(call.name,
                                                     Row()).add(call)
        if name == QT and not BASE.match(call.name) and all(
                BASE.match(frame) for frame in above):
            from_qt.setdefault(call.name, Row()).add(call)
        if name == MAIN and call.name == DISPATCH and DISPATCH not in above:
            messages.append(call)

    lines = [f"== {title}: {(last - first) / 1e6:.1f} s, "
             f"{len(trace.threads)} threads"]
    lines += _table(f"Qt's thread ({QT}): every call into Java", from_qt)
    # Threads of one name together: a thread per errand has a line each.
    named: dict[str, dict[str, Row]] = {}
    for thread, rows in kotlin.items():
        name = trace.threads.get(thread, str(thread))
        into = named.setdefault(name, {})
        for call_name, row in rows.items():
            sum_row = into.setdefault(call_name, Row())
            sum_row.times += row.times
            sum_row.wall += row.wall
            sum_row.cpu += row.cpu
            if row.worst >= sum_row.worst:
                sum_row.worst, sum_row.path = row.worst, row.path
    for name in sorted(named, key=lambda n: (n != MAIN, n)):
        if name != QT:
            lines += _table(f"{name}: the app's Kotlin", named[name])
    late = sorted((m for m in messages if m.wall > FRAME_US),
                  key=lambda m: -m.wall)
    lines += ["", f"  {MAIN}: {len(messages)} messages, {len(late)} longer "
                  f"than a frame ({FRAME_US / 1000:.1f} ms)"]
    for call in late[:ROWS]:
        lines.append(f"    at {(call.began - first) / 1e6:6.2f} s  "
                     f"{milliseconds(call.wall):>8} ms, "
                     f"{milliseconds(call.cpu)} of cpu  {waits_in(call.path)}")
    return "\n".join(lines)


def main(files: list[str]) -> int:
    if not files:
        print(__doc__)
        return 64
    bad = 0
    for file in files:
        path = Path(file)
        try:
            print(report(read(path.read_bytes()), path.stem), end="\n\n")
        except (OSError, TraceError, struct.error) as error:
            print(f"== {path.stem}: {error}\n")
            bad = 1
    return bad


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

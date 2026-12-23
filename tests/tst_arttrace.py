#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
""".github/emulator/arttrace.py: a method trace made by hand, in both of
ART's layouts, comes out as the calls it holds.

    tst_arttrace.py <path to .github/emulator/arttrace.py>
"""

from __future__ import annotations

import importlib.util
import struct
import sys
import unittest
from pathlib import Path

SCRIPT = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else Path(
    __file__).resolve().parents[1] / ".github" / "emulator" / "arttrace.py"
spec = importlib.util.spec_from_file_location("arttrace", SCRIPT)
assert spec and spec.loader
arttrace = importlib.util.module_from_spec(spec)
sys.modules["arttrace"] = arttrace
spec.loader.exec_module(arttrace)

DISPATCH, NOTIFY, BINDER, GRANTED = 0x10, 0x20, 0x30, 0x40
METHODS = {
    DISPATCH: ("android.os.Handler", "dispatchMessage"),
    NOTIFY: ("com.rocha.owlview.Notices", "show"),
    BINDER: ("android.os.BinderProxy", "transact"),
    GRANTED: ("com.rocha.owlview.AppAccess", "granted"),
}
THREADS = {7: "main", 9: "qtMainLoopThread"}
ENTER, EXIT = 0, 1
# Thread, method, action, CPU us, wall us.
EVENTS = [
    (7, BINDER, EXIT, 5, 5),  # Entered before the trace began.
    (7, DISPATCH, ENTER, 10, 1000),
    (7, NOTIFY, ENTER, 20, 1100),
    (9, GRANTED, ENTER, 0, 1200),
    (7, BINDER, ENTER, 30, 1200),
    (9, BINDER, ENTER, 100, 1300),
    (7, BINDER, EXIT, 40, 51_200),
    (9, BINDER, EXIT, 200, 9300),
    (9, GRANTED, EXIT, 300, 9400),
    (7, NOTIFY, EXIT, 60, 51_300),
    (7, DISPATCH, EXIT, 70, 52_000),
    (9, GRANTED, ENTER, 400, 60_000),
    (9, GRANTED, EXIT, 500, 60_500),
]


def summary() -> bytes:
    lines = ["*version", "3", "data-file-overflow=false", "clock=dual",
             "*threads", *(f"{n}\t{name}" for n, name in THREADS.items()),
             "*methods", *(f"{n:#x}\t{c}\t{m}\t()V\tX.kt"
                           for n, (c, m) in METHODS.items()), "*end", ""]
    return "\n".join(lines).encode()


def header(version: int) -> bytes:
    return struct.pack("<IHHQH", 0x574F4C53, version, 32, 0, 14).ljust(
        32, b"\0")


def record(event: tuple[int, int, int, int, int]) -> bytes:
    thread, method, action, cpu, wall = event
    return struct.pack("<HIII", thread, method | action, cpu, wall)


def whole() -> bytes:
    return summary() + header(3) + b"".join(map(record, EVENTS))


def streamed(end: bool = True) -> bytes:
    data = header(0xF3)
    for number, name in THREADS.items():
        data += struct.pack("<HBHH", 0, 2, number, len(name)) + name.encode()
    for number, (owner, name) in METHODS.items():
        line = f"{number:#x}\t{owner}\t{name}\t()V\tX.kt\n".encode()
        data += struct.pack("<HBH", 0, 1, len(line)) + line
    data += b"".join(map(record, EVENTS))
    if end:
        text = summary()
        data += struct.pack("<HBI", 0, 3, len(text)) + text
    return data


class ArtTrace(unittest.TestCase):
    def rows(self, data: bytes) -> dict[tuple[str, str], tuple[int, int]]:
        trace = arttrace.read(data)
        found: dict[tuple[str, str], tuple[int, int]] = {}
        for thread, call, _ in arttrace.calls(trace):
            key = (trace.threads[thread], arttrace.short(call.name))
            times, wall = found.get(key, (0, 0))
            found[key] = (times + 1, wall + call.wall)
        return found

    def test_both_layouts_hold_the_same_calls(self) -> None:
        expected = {
            ("main", "BinderProxy.transact"): (1, 50_000),
            ("main", "Notices.show"): (1, 50_200),
            ("main", "Handler.dispatchMessage"): (1, 51_000),
            ("qtMainLoopThread", "BinderProxy.transact"): (1, 8000),
            ("qtMainLoopThread", "AppAccess.granted"): (2, 8700),
        }
        self.assertEqual(self.rows(whole()), expected)
        self.assertEqual(self.rows(streamed()), expected)

    def test_a_stream_cut_short_keeps_what_came(self) -> None:
        self.assertEqual(self.rows(streamed(end=False)[:-3])[
            ("qtMainLoopThread", "AppAccess.granted")], (2, 8200))

    def test_the_report_names_the_wait_and_the_late_message(self) -> None:
        text = arttrace.report(arttrace.read(whole()), "back")
        self.assertRegex(text, r"2 +8\.7 +8\.2 +0\.4 +AppAccess\.granted"
                               r" > BinderProxy\.transact")
        self.assertIn("1 messages, 1 longer than a frame", text)
        self.assertRegex(text, r"51\.0 ms, 0\.1 of cpu +Notices\.show"
                               r" > BinderProxy\.transact")

    def test_what_isnt_a_trace_says_so(self) -> None:
        for data in (b"", b"nothing", summary(), header(0xF5)):
            with self.assertRaises(arttrace.TraceError):
                arttrace.read(data)


if __name__ == "__main__":
    unittest.main()

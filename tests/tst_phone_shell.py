#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""tools/phone-shell.sh: which way to Android's shell the scripts take.

Stand-ins for adb, native and rish say what each phone would; the two scripts
that source it are run against them.
"""

from __future__ import annotations

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent.parent / "tools"

AGENT = "agent 127.0.0.1:45678 token=abc123"

# Each one notes its call, then answers as its variable says.
ADB = """#!/bin/sh
echo "adb $*" >> "$CALLS"
[ "$1" = -s ] && { serial=$2; shift 2; }
case $1 in
  get-state) [ "$ADB_STATE" = device ] && echo device || { echo "no devices" >&2; exit 1; } ;;
  shell) [ "$ADB_STATE" = device ] || [ -n "$serial" ] || exit 1; echo "$AGENT" ;;
  forward) echo 50001 ;;
esac
"""
NATIVE = """#!/bin/sh
echo "native $*" >> "$CALLS"
[ -n "$NATIVE_SERIAL" ] && echo "$NATIVE_SERIAL"
"""
# rish always exits 0, whatever happened.
RISH = """#!/bin/sh
echo "rish $*" >> "$CALLS"
[ "$SHIZUKU" = on ] || { echo "Server is not running" >&2; exit 0; }
[ -z "$BY_STDERR" ] || exec >&2
case $2 in "echo owl") echo owl ;; *) echo "$AGENT" ;; esac
"""
CURL = """#!/bin/sh
for last; do :; done
echo "curl $last" >> "$CALLS"
"""


class PhoneShell(unittest.TestCase):
    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.bin = Path(folder.name) / "bin"
        self.bin.mkdir()
        self.calls = Path(folder.name) / "calls"
        self.calls.touch()

    def have(self, name: str, text: str) -> None:
        (self.bin / name).write_text(text)
        (self.bin / name).chmod(0o755)

    def run_script(self, *words: str, **env: str) -> subprocess.CompletedProcess[str]:
        self.have("curl", CURL)
        return subprocess.run(
            ["sh", str(TOOLS / words[0]), *words[1:]],
            env={"PATH": f"{self.bin}:/usr/bin:/bin", "CALLS": str(self.calls), "AGENT": AGENT, **env},
            capture_output=True,
            text=True,
            check=False,
        )

    def called(self) -> str:
        return self.calls.read_text()

    def test_a_connected_adb_goes_before_shizuku(self) -> None:
        self.have("adb", ADB)
        self.have("rish", RISH)
        said = self.run_script("debug-bridge.sh", "where", ADB_STATE="device", SHIZUKU="on")
        self.assertEqual(said.stdout, "127.0.0.1:45678 abc123\n", said.stderr)
        self.assertNotIn("rish", self.called())

    def test_shizuku_down_is_no_end(self) -> None:
        # What broke: rish was there, so nothing else was tried.
        self.have("adb", ADB)
        self.have("rish", RISH)
        self.have("native", NATIVE)
        said = self.run_script("debug-bridge.sh", "where", NATIVE_SERIAL="127.0.0.1:40001")
        self.assertEqual(said.stdout, "127.0.0.1:45678 abc123\n", said.stderr)
        self.assertIn("adb -s 127.0.0.1:40001 shell", self.called())

    def test_shizuku_without_adb(self) -> None:
        self.have("adb", ADB)
        self.have("rish", RISH)
        said = self.run_script("debug-bridge.sh", "state", SHIZUKU="on")
        self.assertEqual(said.returncode, 0, said.stderr)
        # On the phone itself: its own address, nothing forwarded.
        self.assertIn("curl http://127.0.0.1:45678/debug/state", self.called())
        self.assertNotIn("forward", self.called())

    def test_shizuku_that_answers_by_stderr(self) -> None:
        # The real one does, on some calls.
        self.have("rish", RISH)
        said = self.run_script("debug-bridge.sh", "where", SHIZUKU="on", BY_STDERR="yes")
        self.assertEqual(said.stdout, "127.0.0.1:45678 abc123\n", said.stderr)

    @unittest.skipIf(os.path.exists("/system/bin/app_process"), "this is a phone")
    def test_from_a_computer_adb_forwards(self) -> None:
        self.have("adb", ADB)
        said = self.run_script("debug-bridge.sh", "state", ADB_STATE="device")
        self.assertEqual(said.returncode, 0, said.stderr)
        self.assertIn("adb forward tcp:0 tcp:45678", self.called())
        self.assertIn("curl http://127.0.0.1:50001/debug/state", self.called())

    def test_nobody_answers(self) -> None:
        self.have("adb", ADB)
        self.have("rish", RISH)
        for script in (["debug-bridge.sh", "state"], ["lldb.sh", "check"]):
            with self.subTest(script=script[0]):
                said = self.run_script(*script)
                self.assertEqual(said.returncode, 1)
                self.assertIn("neither adb nor Shizuku answers", said.stderr)

    def test_adb_of_the_users_own(self) -> None:
        self.have("adb", ADB)
        said = self.run_script("debug-bridge.sh", "where", ADB="adb -s phone1")
        self.assertEqual(said.stdout, "127.0.0.1:45678 abc123\n", said.stderr)
        self.assertNotIn("get-state", self.called())


if __name__ == "__main__":
    unittest.main()

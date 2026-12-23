# SPDX-License-Identifier: BSD-3-Clause
"""What holds the app's threads, by lldb (the user, 2026-12-23: "Usa o
lldb"): the native side of what arttrace.py sees from the Kotlin's. Each
sample stops the app and reads the stacks of its two threads that mustn't
wait, Android's main one and Qt's; the same stacks are counted together. A
call into another process ends in talkWithDriver, a lock in art::Monitor or
a futex, the garbage collector in art::gc.

Loaded by the NDK's lldb, not run by itself:

    OWL_PID=<pid> OWL_OUT=<file> [OWL_REMOTE=<url of lldb-server's platform>]
    [OWL_SAMPLES=150] [OWL_THREADS=qtMainLoopThrea]
    lldb.sh -b -o "command script import lldb_stacks.py"

Names from the Kotlin's own code are few (its frames are ART's to unwind),
and the emulator runs the app's C++ translated from ARM, which lldb can't
follow: both show as an address and its library.
"""

from __future__ import annotations

import faulthandler
import os
import time
from collections import Counter

import lldb

DEPTH = 40  # Frames read of a stack.
SHOWN = 12  # Of them, the innermost that tell one stack from another.
ROWS = 12
PAUSE = 0.03  # Seconds the app runs between two samples.
# ART checks for null by these signals: they are the app's, not a crash.
OWN_SIGNALS = ("SIGSEGV", "SIGBUS", "SIGILL", "SIGTRAP", "SIGUSR1", "SIGQUIT",
               "SIGCHLD", "SIGPIPE")
# Asleep with nothing to do, by the innermost names.
IDLE = ("android::Looper::pollInner", "MessageQueue::pollOnce")


def name_of(frame: lldb.SBFrame) -> str:
    name = frame.GetFunctionName()
    if name:
        return name.split("(")[0]
    module = frame.GetModule().GetFileSpec().GetFilename()
    return f"<{module or 'no library'}>"


def stack_of(thread: lldb.SBThread) -> tuple[str, ...]:
    names: list[str] = []
    for i in range(min(thread.GetNumFrames(), DEPTH)):
        name = name_of(thread.GetFrameAtIndex(i))
        # A run of unknown frames says no more than one.
        if not names or names[-1] != name or not name.startswith("<"):
            names.append(name)
    return tuple(names)


def attach(debugger: lldb.SBDebugger, pid: int, remote: str) -> lldb.SBProcess:
    # By lldb's own commands, each said before it runs: the NDK's lldb died
    # inside the same steps taken by its API (2026-12-23), without a word.
    steps = [f"process attach --pid {pid}"]
    if remote:
        steps = ["platform select remote-android",
                 f"platform connect {remote}", *steps]
    for step in steps:
        print(f"lldb: {step}", flush=True)
        answer = lldb.SBCommandReturnObject()
        debugger.GetCommandInterpreter().HandleCommand(step, answer)
        if not answer.Succeeded():
            raise RuntimeError(f"{step}: {(answer.GetError() or '').strip()}")
    process = debugger.GetSelectedTarget().GetProcess()
    signals = process.GetUnixSignals()
    for name in OWN_SIGNALS:
        number = signals.GetSignalNumberFromName(name)
        signals.SetShouldStop(number, False)
        signals.SetShouldNotify(number, False)
        signals.SetShouldSuppress(number, False)
    return process


def sample(debugger: lldb.SBDebugger) -> str:
    faulthandler.enable()  # Where in this script, if lldb itself falls.
    pid = int(os.environ["OWL_PID"])
    wanted = os.environ.get("OWL_THREADS", "qtMainLoopThrea").split(",")
    samples = int(os.environ.get("OWL_SAMPLES", "150"))
    debugger.SetAsync(False)
    process = attach(debugger, pid, os.environ.get("OWL_REMOTE", ""))
    seen: dict[str, Counter[tuple[str, ...]]] = {}
    taken = 0
    debugger.SetAsync(True)
    listener = debugger.GetListener()

    def wait_for(state: int) -> bool:
        event = lldb.SBEvent()
        until = time.monotonic() + 20
        while process.GetState() != state:
            if (process.GetState() == lldb.eStateExited or
                    time.monotonic() > until):
                return False
            listener.WaitForEvent(1, event)
        return True

    try:
        while taken < samples:
            for thread in process:
                name = thread.GetName() or ""
                if thread.GetThreadID() == pid:
                    name = "main"
                elif name not in wanted:
                    continue
                seen.setdefault(name, Counter())[stack_of(thread)] += 1
            taken += 1
            process.Continue()
            if not wait_for(lldb.eStateRunning):
                break
            time.sleep(PAUSE)
            process.Stop()
            if not wait_for(lldb.eStateStopped):
                break
    finally:
        process.Detach()

    lines = [f"lldb: {taken} samples of {pid}"]
    for name, stacks in sorted(seen.items()):
        shown: Counter[tuple[str, ...]] = Counter()
        idle = 0
        for stack, times in stacks.items():
            if any(word in frame for frame in stack[:6] for word in IDLE):
                idle += times
            else:
                shown[stack[:SHOWN]] += times
        lines += ["", f"== {name}: idle in {idle} of {taken}"]
        for stack, times in shown.most_common(ROWS):
            lines.append(f"  {times:4}  " + " < ".join(stack))
    return "\n".join(lines) + "\n"


def __lldb_init_module(debugger: lldb.SBDebugger, _: dict[str, object]
                       ) -> None:
    try:
        text = sample(debugger)
    except RuntimeError as error:
        text = f"lldb: {error}\n"
    with open(os.environ["OWL_OUT"], "w", encoding="utf-8") as out:
        out.write(text)
    print(text)

#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Clang ASTs of the project's own sources, from a compile database.

  emit_ast.py <compile_commands.json> <source dir> <out dir> [jobs]

Each C/C++ file under <source dir>/src is compiled again with its own command,
-emit-ast in place of -c, into <out dir>/src/<file>.ast. The command keeps the
precompiled header, so an AST loads only while the build's .pch is the one it
was made with; it is made again whenever its object file is newer (Ninja
rebuilds the object when the PCH or a header changes). Read one with:

  clang-check -ast-dump -ast-dump-filter=PlayerSession <file>.ast --
"""

from __future__ import annotations

import concurrent.futures
import json
import os
import shlex
import subprocess
import sys
from typing import Any

SUFFIXES = (".c", ".cc", ".cpp", ".cxx")
# Flags that take the next argument and only matter to the object file.
WITH_VALUE = {"-o", "-MT", "-MF", "-MQ"}
ALONE = {"-c", "-MD", "-MMD"}
LAUNCHERS = {"ccache", "sccache"}


def ast_command(entry: dict[str, Any], out: str) -> list[str]:
    args: list[str] = (entry.get("arguments")
                       or shlex.split(entry["command"]))
    if os.path.basename(args[0]) in LAUNCHERS:
        args = args[1:]
    kept: list[str] = []
    skip = False
    for arg in args:
        if skip:
            skip = False
        elif arg in WITH_VALUE:
            skip = True
        elif arg not in ALONE:
            kept.append(arg)
    return kept + ["-emit-ast", "-o", out]


def stale(out: str, inputs: list[str]) -> bool:
    if not os.path.exists(out):
        return True
    made = os.path.getmtime(out)
    return any(os.path.exists(p) and os.path.getmtime(p) > made for p in inputs)


def main() -> None:
    if len(sys.argv) not in (4, 5):
        sys.exit(__doc__ or "")
    database, source_dir, out_dir = (os.path.abspath(a) for a in sys.argv[1:4])
    jobs = int(sys.argv[4]) if len(sys.argv) == 5 else 3
    src = os.path.join(source_dir, "src") + os.sep

    # (source, directory, command, out) for each AST to make.
    work: list[tuple[str, str, list[str], str]] = []
    with open(database, encoding="utf-8") as f:
        entries: list[dict[str, Any]] = json.load(f)
        for entry in entries:
            directory: str = entry["directory"]
            source = os.path.normpath(os.path.join(directory, entry["file"]))
            if not source.startswith(src) or not source.endswith(SUFFIXES):
                continue
            out = os.path.join(out_dir, os.path.relpath(source, source_dir) + ".ast")
            inputs = [source]
            if "output" in entry:
                inputs.append(os.path.join(directory, entry["output"]))
            if stale(out, inputs):
                work.append((source, directory, ast_command(entry, out), out))
    if not work:
        print("ASTs up to date in", out_dir)
        return

    def run(item: tuple[str, str, list[str], str]
            ) -> tuple[str, subprocess.CompletedProcess[str]]:
        source, directory, command, out = item
        os.makedirs(os.path.dirname(out), exist_ok=True)
        done = subprocess.run(command, cwd=directory, capture_output=True,
                              text=True, check=False)
        if done.returncode != 0 and os.path.exists(out):
            os.remove(out)  # A broken AST is no AST.
        return source, done

    failed = 0
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for n, (source, done) in enumerate(pool.map(run, work), 1):
            print(f"[{n}/{len(work)}] {os.path.relpath(source, source_dir)}.ast",
                  flush=True)
            if done.returncode != 0:
                failed += 1
                sys.stderr.write(done.stderr)
    if failed:
        sys.exit(f"{failed} of {len(work)} ASTs failed")


if __name__ == "__main__":
    main()

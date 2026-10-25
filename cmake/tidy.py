#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""clang-tidy on the project's own sources (.clang-tidy at the root).

All of src/, from a compile database (the tidy target, the cloud):
  tidy.py all <compile_commands.json> <source dir> [--clang-tidy PATH]
          [--jobs N] [--no-pch] [--fix] [--checks GLOBS]

--fix applies clang-tidy's fixes one file at a time (two files at once would
rewrite a header they share over each other); --checks narrows .clang-tidy's
list, e.g. to the checks whose fixes are mechanical.

One file, as a build's CXX_CLANG_TIDY (CMake appends the source, "--" and the
compile command); sources outside src/ (moc, qrc, QML type registrations) are
skipped:
  tidy.py compile <source dir> <clang-tidy> <source> -- <compile command>

--no-pch drops the precompiled header from the commands: a .pch loads only in
the clang version that made it, and the cloud's clang-tidy is not the NDK's.
Without it each file parses its headers itself (slower; a file that leaned on
the PCH for an include then fails, which is a missing include).
"""

from __future__ import annotations

import collections
import concurrent.futures
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
from typing import Any

SUFFIXES = (".c", ".cc", ".cpp", ".cxx")
LAUNCHERS = {"ccache", "sccache"}
FINDING = re.compile(r"^(.+?:\d+:\d+): (?:warning|error): .* \[([\w.,-]+)\]$",
                     re.M)


def under_src(path: str, source_dir: str) -> bool:
    src = os.path.join(os.path.abspath(source_dir), "src") + os.sep
    return os.path.abspath(path).startswith(src) and path.endswith(SUFFIXES)


def without_pch(args: list[str]) -> list[str]:
    """The command less CMake's PCH flags: -Winvalid-pch and the -Xclang pairs
    -include-pch <pch> and -include <hxx>."""
    out: list[str] = []
    i = 0
    while i < len(args):
        if args[i] == "-Winvalid-pch":
            i += 1
        elif (args[i] == "-Xclang" and i + 3 < len(args)
              and args[i + 1] in ("-include-pch", "-include")
              and args[i + 2] == "-Xclang"):
            i += 4
        else:
            out.append(args[i])
            i += 1
    return out


def compile_mode(argv: list[str]) -> int:
    source_dir, clang_tidy = argv[0], argv[1]
    if "--" not in argv:
        sys.exit("tidy.py compile: no -- before the compile command")
    cut = argv.index("--")
    source, command = argv[cut - 1], argv[cut + 1:]
    if not under_src(source, source_dir):
        return 0
    # As CMake would call clang-tidy itself.
    return subprocess.run([clang_tidy, "--quiet", source, "--", *command],
                          check=False).returncode


def all_mode(argv: list[str]) -> int:
    flags = {"--clang-tidy": "clang-tidy", "--jobs": "3", "--checks": ""}
    switches: set[str] = set()
    rest: list[str] = []
    it = iter(argv)
    for arg in it:
        name, eq, value = arg.partition("=")
        if eq and name in flags:  # --checks=-*,a,b
            flags[name] = value
        elif arg in flags:
            flags[arg] = next(it)
        elif arg in ("--no-pch", "--fix"):
            switches.add(arg)
        else:
            rest.append(arg)
    if len(rest) != 2:
        sys.exit(__doc__ or "")
    database, source_dir = rest

    entries: list[dict[str, Any]] = []
    with open(database, encoding="utf-8") as f:
        database_entries: list[dict[str, Any]] = json.load(f)
        for entry in database_entries:
            directory: str = entry["directory"]
            name: str = entry["file"]
            source = os.path.normpath(os.path.join(directory, name))
            if not under_src(source, source_dir):
                continue
            args: list[str] = (entry.get("arguments")
                               or shlex.split(entry["command"]))
            if os.path.basename(args[0]) in LAUNCHERS:
                args = args[1:]
            if "--no-pch" in switches:
                args = without_pch(args)
            entries.append({"directory": directory, "file": source,
                            "arguments": args})
    if not entries:
        sys.exit(f"no sources of {source_dir}/src in {database}")

    # A database of src/ alone, the commands as they will be checked.
    work = tempfile.mkdtemp(prefix="tidy-")
    with open(os.path.join(work, "compile_commands.json"), "w",
              encoding="utf-8") as f:
        json.dump(entries, f)

    def run(entry: dict[str, Any]
            ) -> tuple[str, subprocess.CompletedProcess[str]]:
        file: str = entry["file"]
        command = [flags["--clang-tidy"], "--quiet", "-p", work, file]
        if "--fix" in switches:
            command.append("--fix")
        if flags["--checks"]:
            command.append("--checks=" + flags["--checks"])
        return file, subprocess.run(command, capture_output=True, text=True,
                                    check=False)

    # A header's finding comes once per source that includes it: counted once.
    seen: set[tuple[str, str]] = set()
    counts: collections.Counter[str] = collections.Counter()
    failed = 0
    jobs = 1 if "--fix" in switches else int(flags["--jobs"])
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for n, (source, done) in enumerate(pool.map(run, entries), 1):
            print(f"[{n}/{len(entries)}] {os.path.relpath(source, source_dir)}",
                  flush=True)
            sys.stdout.write(done.stdout)
            if done.returncode != 0:
                failed += 1
                sys.stdout.write(done.stderr)
            for where, checks in FINDING.findall(done.stdout):
                # An error's list ends with -warnings-as-errors.
                for check in checks.split(","):
                    if not check.startswith("-") and (where, check) not in seen:
                        seen.add((where, check))
                        counts[check] += 1
    print(f"\n{sum(counts.values())} findings (each place once) in "
          f"{len(entries)} files:")
    for check, n in counts.most_common():
        print(f"{n:6}  {check}")
    return 1 if failed else 0


def main() -> None:
    if len(sys.argv) < 2 or sys.argv[1] not in ("all", "compile"):
        sys.exit(__doc__ or "")
    mode = compile_mode if sys.argv[1] == "compile" else all_mode
    sys.exit(mode(sys.argv[2:]))


if __name__ == "__main__":
    main()

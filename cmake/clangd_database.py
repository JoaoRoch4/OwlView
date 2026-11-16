#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""clangd's compile database: CMake's, plus one entry per source a unity block
compiles (cmake/unity.cmake), with its block's command.

  clangd_database.py <build dir>

CMake lists a unity block's Unity/unity_<name>_cxx.cxx in compile_commands.json,
not the sources it includes, so clangd guessed a member's flags from the file
of the nearest name, another target's at times: src/clipboard.cpp took
avifhandler.cpp's, an image plugin's, and showed 13 errors (2026-11-16). This
writes <build dir>/clangd/compile_commands.json, which .clangd points clangd
at. The checks keep reading CMake's own, so they skip the members (stable
files need no clang-tidy, the user's call), but their clangd uses this one, so
the members' headers get their own flags.
"""

from __future__ import annotations

import json
import os
import re
import sys
from pathlib import Path

UNITY = re.compile(r"/Unity/unity_\w+_cxx\.cxx$")
MEMBER = re.compile(r'^#include "([^"]+)"$', re.M)


def with_members(entries: list[dict[str, str]]) -> list[dict[str, str]]:
    """entries, then each unity block's members with the block's command."""
    out = list(entries)
    for entry in entries:
        unity = os.path.join(entry["directory"], entry["file"])
        if not UNITY.search(unity):
            continue
        for member in MEMBER.findall(Path(unity).read_text(encoding="utf-8")):
            copy = dict(entry, file=member)
            if "command" in copy:
                copy["command"] = copy["command"].replace(entry["file"], member)
            out.append(copy)
    return out


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    build = Path(sys.argv[1])
    entries: list[dict[str, str]] = json.loads(
        (build / "compile_commands.json").read_text(encoding="utf-8"))
    target = build / "clangd" / "compile_commands.json"
    target.parent.mkdir(exist_ok=True)
    target.write_text(json.dumps(with_members(entries), indent=2) + "\n",
                      encoding="utf-8")


if __name__ == "__main__":
    main()

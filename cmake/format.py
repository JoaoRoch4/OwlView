#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""clang-format on the project's C/C++ sources, the list ~/CLAUDE.md names.

  format.py <source dir> <clang-format> [--check]

The files are git's, tracked or not yet added, less the ignored ones (build
dirs, Emacs's locks and autosaves): git ls-files -co --exclude-standard, and
of those only the ones still here: a tracked file deleted but not yet
committed stays in git's index, and clang-format stopped every build on it
(buildInteractive/, 2026-12-03). GLSL and vendored code have none of these
suffixes. With --check nothing is
written, and a file that would change fails (clang-format --dry-run --Werror).
clang-format -i rewrites only the files it changes, so Ninja recompiles only
those.
"""

import subprocess
import sys
from pathlib import Path

PATTERNS = ["*.c", "*.cc", "*.cpp", "*.cxx", "*.h", "*.hh", "*.hpp"]


def sources(source_dir: str) -> list[str]:
    """The C/C++ files to format, relative to source_dir: git's, tracked or
    not, that are still on disk."""
    listed = subprocess.run(
        ["git", "ls-files", "-co", "--exclude-standard", "-z", "--", *PATTERNS],
        cwd=source_dir, capture_output=True, text=True, check=True)
    return [f for f in listed.stdout.split("\0")
            if f and Path(source_dir, f).is_file()]


def main() -> None:
    if len(sys.argv) not in (3, 4) or sys.argv[3:] not in ([], ["--check"]):
        sys.exit(__doc__)
    source_dir, clang_format = sys.argv[1:3]
    check = len(sys.argv) == 4
    files = sources(source_dir)
    if not files:
        return
    flags = ["--dry-run", "--Werror"] if check else ["-i"]
    sys.exit(subprocess.run([clang_format, *flags, *files],
                            cwd=source_dir).returncode)


if __name__ == "__main__":
    main()

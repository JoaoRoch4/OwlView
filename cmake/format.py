#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""clang-format on the project's C/C++ sources, the list ~/CLAUDE.md names.

  format.py <source dir> <clang-format> [--check]

The files are git's, tracked or not yet added, less the ignored ones (build
dirs, Emacs's locks and autosaves): git ls-files -co --exclude-standard. GLSL
and vendored code have none of these suffixes. With --check nothing is
written, and a file that would change fails (clang-format --dry-run --Werror).
clang-format -i rewrites only the files it changes, so Ninja recompiles only
those.
"""

import subprocess
import sys

PATTERNS = ["*.c", "*.cc", "*.cpp", "*.cxx", "*.h", "*.hh", "*.hpp"]


def main():
    if len(sys.argv) not in (3, 4) or sys.argv[3:] not in ([], ["--check"]):
        sys.exit(__doc__)
    source_dir, clang_format = sys.argv[1:3]
    check = len(sys.argv) == 4
    listed = subprocess.run(
        ["git", "ls-files", "-co", "--exclude-standard", "-z", "--", *PATTERNS],
        cwd=source_dir, capture_output=True, text=True, check=True)
    files = [f for f in listed.stdout.split("\0") if f]
    if not files:
        return
    flags = ["--dry-run", "--Werror"] if check else ["-i"]
    sys.exit(subprocess.run([clang_format, *flags, *files],
                            cwd=source_dir).returncode)


if __name__ == "__main__":
    main()

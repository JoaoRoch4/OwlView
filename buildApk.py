#!/usr/bin/env python3
"""Builds the APK from the C++ and QML sources and updates it on the phone.

The code is the buildapk package (its __init__.py says what each step does);
this file finds the project's root and runs it. ./buildApk.py --help lists
the options, --usage gives examples.
"""

from __future__ import annotations

import os
import sys
from pathlib import Path


def project_root() -> Path:
    """This file's folder, or, compiled into the ELF (Nuitka onefile, whose
    code runs from a folder it unpacks into), the ELF's own."""
    if "__compiled__" in globals():
        return Path(os.path.realpath(sys.argv[0])).parent
    return Path(os.path.realpath(__file__)).parent


if __name__ == "__main__":
    ROOT = project_root()
    sys.path.insert(0, str(ROOT))
    from buildapk.runner import main

    sys.exit(main(ROOT))

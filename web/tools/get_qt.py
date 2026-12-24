#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Qt for WebAssembly, as .github/qt-download.py gets the other two.

    web/tools/get_qt.py 6.12.1 /opt/Qt      # /opt/Qt/6.12.1/wasm_singlethread

A file of its own: the workflows' Qt caches are kept under that script's
hash, and one more target in it would throw them all away.
"""

import importlib.util
import sys
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[2] / ".github" / "qt-download.py"


def main() -> int:
    spec = importlib.util.spec_from_file_location("qt_download", SCRIPT)
    assert spec and spec.loader
    download = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = download
    spec.loader.exec_module(download)
    download.TARGETS["wasm"] = download.Target(
        "wasm_singlethread",
        "all_os/wasm/qt6_{tag}/qt6_{tag}_wasm_singlethread",
        "qt.qt6.{tag}.wasm_singlethread",
        "qt.qt6.{tag}.addons.{addon}.wasm_singlethread",
    )
    version, dest = sys.argv[1:3]
    sys.argv[1:] = [version, dest, "wasm", "--addons", "qtshadertools"]
    failed = download.main()
    # The archives are made on Windows: no file in them can be run.
    qt = Path(dest) / version / "wasm_singlethread"
    for folder in ("bin", "libexec"):
        for file in (qt / folder).glob("*"):
            file.chmod(0o755)
    return failed


if __name__ == "__main__":
    sys.exit(main())

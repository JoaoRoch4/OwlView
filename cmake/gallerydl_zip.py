#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Makes the APK's assets/gallerydl.zip: gallery-dl and its dependencies,
pinned in android/gallerydl/requirements.txt, as pure-Python wheels for
youtubedl-android's Python 3.12, unpacked into one zip that the app puts on
PYTHONPATH (GalleryDl.kt).

    gallerydl_zip.py <requirements.txt> <out.zip> <wheel cache dir>
"""
import subprocess
import sys
import zipfile
from pathlib import Path


def main() -> int:
    requirements, out, cache = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
    cache.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        [sys.executable, "-m", "pip", "download", "--quiet", "--no-deps",
         "--only-binary=:all:", "--platform", "any", "--python-version", "3.12",
         "--implementation", "py", "--abi", "none",
         "-r", str(requirements), "-d", str(cache)],
        check=True)
    wanted = {line.split("==")[0].strip().lower().replace("-", "_")
              for line in requirements.read_text().splitlines()
              if line.strip() and not line.startswith("#")}
    out.parent.mkdir(parents=True, exist_ok=True)
    part = out.with_suffix(".part")
    with zipfile.ZipFile(part, "w", zipfile.ZIP_DEFLATED) as bundle:
        for wheel in sorted(cache.glob("*.whl")):
            name = wheel.name.split("-")[0].lower()
            if name not in wanted:
                continue
            with zipfile.ZipFile(wheel) as source:
                for item in source.infolist():
                    # Console scripts' launchers are of no use on PYTHONPATH.
                    if ".data/" in item.filename:
                        continue
                    bundle.writestr(item, source.read(item))
    part.replace(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

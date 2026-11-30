# /// script
# requires-python = ">=3.15"
# dependencies = ["pyyaml>=6,<7", "types-pyyaml>=6,<7"]
# ///
# SPDX-License-Identifier: BSD-3-Clause
# pyright: strict
"""Writes a YAML fixture as the JSON the code under test reads.

The fixtures are YAML so they can say why each entry is there (JSON has no
comments, the user's word of 2026-11-30); the build converts each one
(CMakeLists.txt, codeindex_fixtures).

Usage: uv run --script tojson.py <fixture.yaml> <out.json>"""

import json
import sys
from pathlib import Path

import yaml


def main(source: str, target: str) -> None:
    with open(source, encoding="utf-8") as file:
        data = yaml.safe_load(file)
    Path(target).parent.mkdir(parents=True, exist_ok=True)
    with open(target, "w", encoding="utf-8") as file:
        json.dump(data, file, indent=2, ensure_ascii=False)
        file.write("\n")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])

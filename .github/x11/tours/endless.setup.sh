#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The endless tour's pictures (run.sh runs it before the app): media/real's
# (README.md there: sources and licenses) three times over, newer than all of
# media.sh's, so the strip the player scrolls is long and all pictures at its
# start.
#
#   .github/x11/tours/endless.setup.sh <home>
set -euo pipefail

home=$1
real="$(dirname "$0")/../media/real"
mkdir -p "$home/Pictures/Endless"
age=0
for turn in 1 2 3; do
  for file in "$real"/*.jpg; do
    copy="$home/Pictures/Endless/$turn-$(basename "$file")"
    cp "$file" "$copy"
    touch -d "+1 hour -$age minutes" "$copy"
    age=$((age + 1))
  done
done

#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The real tour's media (run.sh runs it before the app): the real videos and
# pictures of media/real (README.md there: sources and licenses) in the
# app's Movies and Pictures, beside media.sh's test patterns.
#
#   .github/x11/tours/real.setup.sh <home>
set -euo pipefail

home=$1
real="$(dirname "$0")/../media/real"
mkdir -p "$home/Movies/Real" "$home/Pictures/Real"
cp "$real"/*.mp4 "$home/Movies/Real/"
cp "$real"/*.jpg "$home/Pictures/Real/"

#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The blur tour's media and settings (run.sh runs it before the app): the
# real tour's videos and pictures, and the thumbnails and names hidden
# (`blur on`, Preferences.blurThumbs).
#
#   .github/x11/tours/blur.setup.sh <home>
set -euo pipefail

"$(dirname "$0")/real.setup.sh" "$1"
printf '[prefs]\nlogLevel=info\nblurThumbs=true\n' \
  >"$XDG_CONFIG_HOME/Rocha/MediaPlayer Scratch.conf"

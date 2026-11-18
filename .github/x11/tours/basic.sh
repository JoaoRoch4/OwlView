# SPDX-License-Identifier: BSD-3-Clause
#
# The home screen and its left rail, at the places the user's screenshots of
# 2026-11-18 show (720x1604: the rail at x=36; Home 202, Folders 282,
# Playlists 362, Search 442; further down the player's drawers). Sourced by
# run.sh, which has shot, tap, hold, swipe, key and type_text.

sleep 3 # The index's first walk.
shot for-you
tap 36 362
shot playlists
tap 36 282
shot folders
tap 36 442
shot search
tap 36 202
shot home

# The rail's lower part (the drawers), each closed by Back.
for y in 684 766 846 926 1006 1086; do
  tap 36 "$y" 2
  shot "rail-$y"
  key XF86Back
done
shot after-back

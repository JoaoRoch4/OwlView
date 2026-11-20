# SPDX-License-Identifier: BSD-3-Clause
#
# Home's top line (AutorTodo, 2026-11-20: "o cabeçalho em cima some e não
# volta mais nem com gesto de descer"): it goes a second after a touch, and
# a pull down at the list's top should bring it back, on each tab. Sourced
# by run.sh, which has shot, tap, hold, swipe, key and type_text. The
# touches are swipes, never taps on the list: a tap opens the tile under it.

sleep 3 # The index's first walk.
shot for-you

# A short scroll down starts the count: the line goes a second after it.
swipe 400 1300 400 1150
sleep 3
shot for-you-idle

# Back to the top and past it: the pull.
swipe 400 500 400 1300
shot for-you-pulled
sleep 2
shot for-you-pulled-later

# Scrolled well down, then back up to the top and past it.
swipe 400 1300 400 500
sleep 2
shot for-you-scrolled
swipe 400 500 400 1300
sleep 1
swipe 400 500 400 1300
shot for-you-back-at-top
sleep 2
shot for-you-back-later

# The other tabs (the rail: Folders 282, Playlists 362), the rail first
# brought back by a swipe right; then the same scroll, wait and pull.
swipe 100 800 500 800
tap 36 282 2
swipe 400 1300 400 1150
sleep 3
shot folders-idle
swipe 400 500 400 1300
shot folders-pulled
swipe 100 800 500 800
tap 36 362 2
swipe 400 1300 400 1150
sleep 3
shot playlists-idle
swipe 400 500 400 1300
shot playlists-pulled

# SPDX-License-Identifier: BSD-3-Clause
#
# `blur on` over real pictures (blur.setup.sh): nothing on show may be made
# out, nor any file's name read. The Home as a grid and as a list, the view
# menu with the switch, a picture and a video in the player, a drawer.
# Sourced by run.sh, which has shot, tap, hold, swipe, key and type_text.

sleep 12 # The index's first walk, and the first thumbnails.
shot for-you
# The top line's view button: held, its menu; tapped, the next view.
hold 484 56
shot view-menu
key XF86Back
sleep 1
# A picture of the grid, then a video, in the player.
tap 190 460 4
shot player-picture
key XF86Back
sleep 2
tap 530 1290 5
shot player-video
key XF86Back
sleep 2
shot back-home
swipe 360 700 360 1300 # A pull: the top line back.
tap 484 56 3
shot list
# The files' drawer, in Pictures.
swipe 4 800 260 800
tap 36 616 3
tap 670 126 3
shot files
key XF86Back

# SPDX-License-Identifier: BSD-3-Clause
#
# `blur on` over real pictures (blur.setup.sh): nothing on show may be made
# out, nor any file's name read. The Home in its views, the view menu with
# the switch, a drawer; then the switch off, and everything back. Sourced by
# run.sh, which has shot, tap, hold, swipe, key and type_text.

sleep 12 # The index's first walk, and the first thumbnails.
shot for-you
# The top line's view button: a tap is the next view.
for view in 2 3 4; do
  tap 484 56 3
  shot "view-$view"
done
hold 484 56
shot view-menu
key XF86Back
# The files' drawer, in Pictures.
swipe 4 800 260 800
tap 36 616 3
tap 670 126 3
shot files
key XF86Back

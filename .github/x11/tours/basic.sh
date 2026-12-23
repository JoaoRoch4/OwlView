# SPDX-License-Identifier: BSD-3-Clause
#
# The home screen, its left rail and what each item opens, at the places of
# readme.sh (720x1604: the rail at x=36, an item every 80 px; Now playing and
# Conversions aren't there), read from the pictures of 2026-12-23. The rail
# hides by itself, so each step swipes it back in before its tap. Quit is only
# seen: a tap would end the app, which run.sh takes for a crash. Sourced by
# run.sh, which has shot, tap, hold, swipe, key and type_text.

# A rail item at y: the rail swiped in from the left edge, then the tap.
rail() {
  swipe 4 800 260 800
  tap 36 "$1" 2
}

sleep 3 # The index's first walk.
shot for-you
swipe 4 800 260 800
shot rail
for item in playlists:294 folders:214 tags:454 search:374 home:134; do
  rail "${item#*:}"
  shot "${item%:*}"
done

# The drawers and the windows, each closed by Back.
for item in playlist:536 files:616 downloads:696 link:776 settings:856 info:936; do
  rail "${item#*:}"
  shot "${item%:*}"
  if [ "${item%:*}" = info ]; then
    swipe 360 1200 360 500 # Down to the libraries.
    shot info-end
  fi
  key XF86Back
done
shot after-back

# Settings' last tab, Credits: from its top to the notice at its end.
rail 856
swipe 650 156 60 156
swipe 650 156 60 156
tap 640 156 2
shot credits
for _ in $(seq 14); do
  swipe 360 1400 360 200
done
shot credits-end

# SPDX-License-Identifier: BSD-3-Clause
#
# The player's endless scrolling (StageStrip), thrown up and down as a finger
# does (the user, 2026-12-26: "Olha como tá horrível o Infinite Scroll"; "E
# roda um perf tambem": x11.yml -f tour=endless -f perf=true). After each throw
# there is a picture in the middle of the screen, and nothing moves once it
# stopped. Then the arrows at the top turn it sideways. Sourced by run.sh.

# The middle of the last picture is no black hole.
expect_picture() {
  local light
  light=$(convert "$shot_file[360x200+180+702]" -colorspace Gray \
    -format '%[fx:maxima*100]' info:)
  if ! awk -v l="$light" 'BEGIN { exit !(l > 12) }'; then
    echo "Tour check failed: $1: black in the middle ($light)" >&2
    mismatches="$mismatches $1: black;"
  fi
}
# Stopped: the screen a second later is the same. No controls either.
expect_still() {
  sleep 3
  shot "$1"
  expect_picture "$1"
  first=$shot_file
  sleep 1
  shot "$1-after"
  expect_same "$first" "$shot_file" 720x1604+0+0 "$1: it moved on"
}

# It went somewhere: the middle isn't what it was in the picture $1.
expect_moved() {
  local differ
  differ=$(compare -metric AE -fuzz 15% "$1[360x900+180+352]" \
    "$shot_file[360x900+180+352]" null: 2>&1 || true)
  if ! awk -v d="${differ%% *}" 'BEGIN { exit !(d + 0 > 16200) }'; then
    echo "Tour check failed: $2: it didn't scroll ($differ pixels differ)" >&2
    mismatches="$mismatches $2: no scroll;"
  fi
}

sleep 8 # The index's first walk and the thumbnails.
shot home
# A tile in the middle of the screen: the empty player's "Click here to open
# media file" under Home took that tap too, and the file drawer opened over the
# picture (0.1.180 and before): the throws below would scroll its list.
tap 460 800 2
shot opened
expect_picture opened
opened=$shot_file

# Up the queue and back, more back than up: past the first one too.
for turn in 1 2 3 4 5 6 7 8; do
  swipe 360 1300 360 500
  swipe 360 1200 360 700
done
expect_still down
expect_moved "$opened" down
down=$shot_file
for turn in 1 2 3 4 5 6; do
  swipe 360 500 360 1300
  swipe 360 700 360 1200
  swipe 360 1200 360 900
done
expect_still up
expect_moved "$down" up
for turn in 1 2 3 4 5 6; do
  swipe 360 500 360 1300
done
expect_still first

# A finger sideways turns nothing.
swipe 600 800 200 800
shot sideways-finger
# (Under the top corner: here a mouse's pointer came, and brings the controls.)
expect_same "$first" "$shot_file" 720x1400+0+204 "a finger turned it"

# The arrows beside the infinity do, once the pointer brought them.
point_move 300 90
sleep 1
shot controls
tap 288 62 2
shot turned
expect_picture turned
turned=$shot_file
swipe 560 800 200 800
swipe 560 800 160 800
expect_still sideways
expect_moved "$turned" sideways

# SPDX-License-Identifier: BSD-3-Clause
#
# A picture opened (the user, 2026-12-12: "Quando você abre uma foto, ainda
# aparecem os controles do player"): media.sh's Pictures/photo.png from the
# For you tab's second tile row (530, 1070), pictured at once and as the
# seconds pass, then the same after a video, then the Files drawer. Sourced
# by run.sh.

# The screen at 0.3 s, 1 s, 2 s and 5 s after what came before.
watch() {
  sleep 0.3
  shot "$1-0.3s"
  first=$shot_file
  sleep 0.7
  shot "$1-1s"
  sleep 1
  shot "$1-2s"
  sleep 3
  shot "$1-5s"
}
# A picture just opened shows no controls: its top band (the i, the gear
# and the X) and its bottom band (the bar) at 0.3 s as at 5 s.
expect_bare() {
  expect_same "$first" "$shot_file" 720x160+0+0 "$1: controls at the top"
  expect_same "$first" "$shot_file" 720x170+0+1434 "$1: controls at the bottom"
}

sleep 8 # The index's first walk and the thumbnails.
shot home
tap 530 1070 0
watch photo
expect_bare photo
tap 360 800 0 # A tap on the picture: the controls come.
watch photo-tap
key XF86Back
shot back

# A video first, then the picture.
tap 530 780 3
shot video
key XF86Back
tap 530 1070 0
watch photo-after-video
expect_bare photo-after-video
key XF86Back

# The Files drawer (the rail's outline folder).
tap 36 618 2
shot files

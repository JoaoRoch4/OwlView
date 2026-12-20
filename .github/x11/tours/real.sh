# SPDX-License-Identifier: BSD-3-Clause
#
# Real videos and pictures (media/real; the user, 2026-12-20: "testa no X11
# de lá"): their thumbnails made as KTX2 pages (the ASTC thumbnails plan),
# shown at once, written in the background, and read back from the .ktx2
# when the screen asks again. The app's log (run.sh turns it on) has the
# "thumbs: ktx2 ..." and "thumbs: upload ..." lines. Sourced by run.sh.
sleep 10 # The index's first walk and the first thumbnails.
shot for-you
swipe 360 1200 360 400
shot for-you-scrolled
tap 36 282
shot folders
tap 36 202
sleep 3
shot home
# The pages are written on a low-priority thread (UASTC is slow): time for
# them, then the screens again, now read from the .ktx2 files.
sleep 90
tap 36 362
sleep 1
tap 36 202
sleep 3
shot home-from-ktx2
swipe 360 1200 360 400
shot home-from-ktx2-scrolled

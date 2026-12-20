#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# Test media for the X11 tour (run.sh), made by FFmpeg in <home>'s media
# folders, the ones the app's index walks (MediaIndex::rootsIn: Movies,
# Download, DCIM, Pictures, Music): a landscape and a portrait video, a GIF,
# a picture and a sound, each a day older than the one before, so the
# "newest first" order is known.
#
#   .github/x11/media.sh <home>
set -euo pipefail

home=$1
mkdir -p "$home"/{Movies,Download,DCIM,Pictures,Music}
make() {
  ffmpeg -hide_banner -loglevel error -y "$@"
}
# VIDEO_CODEC: H.264, or MPEG-4 where FFmpeg has no H.264 encoder.
. "$(dirname "$0")/videocodec.sh"
make -f lavfi -i testsrc2=size=1280x720:rate=30 \
  -f lavfi -i sine=frequency=440:sample_rate=48000 -t 12 \
  "${VIDEO_CODEC[@]}" -pix_fmt yuv420p -c:a aac -shortest "$home/Movies/landscape.mp4"
make -f lavfi -i testsrc2=size=720x1280:rate=30 \
  -f lavfi -i sine=frequency=550:sample_rate=48000 -t 8 \
  "${VIDEO_CODEC[@]}" -pix_fmt yuv420p -c:a aac -shortest "$home/DCIM/portrait.mp4"
make -f lavfi -i testsrc2=size=320x240:rate=10 -t 3 "$home/Download/clip.gif"
make -f lavfi -i testsrc2=size=1024x768 -frames:v 1 "$home/Pictures/photo.png"
make -f lavfi -i sine=frequency=330:sample_rate=48000 -t 6 \
  -c:a aac "$home/Music/tone.m4a"

age=0
for file in Movies/landscape.mp4 DCIM/portrait.mp4 Download/clip.gif \
  Pictures/photo.png Music/tone.m4a; do
  touch -d "-$age days" "$home/$file"
  age=$((age + 1))
done

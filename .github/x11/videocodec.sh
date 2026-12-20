#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# Sourced by the tours' media scripts: VIDEO_CODEC, the encoder arguments
# for the test videos, H.264 as the phone's camera writes. libx264 where
# this FFmpeg has it; in the cloud, vcpkg's FFmpeg (vcpkg.json's ffmpeg-cli,
# x11.yml puts it first on PATH) with OpenH264's encoder, built from source;
# else FFmpeg's own MPEG-4 Part 2 encoder, which every FFmpeg has. Each is
# checked by encoding a frame: a listed encoder can still be a stub that
# fails when it runs (Fedora's ffmpeg-free lists libopenh264 without
# Cisco's library).
works() {
  ffmpeg -hide_banner -loglevel error -f lavfi -i testsrc2=size=64x64 \
    -frames:v 1 -pix_fmt yuv420p -c:v "$1" -f null - 2>/dev/null
}
if works libx264; then
  VIDEO_CODEC=(-c:v libx264 -preset veryfast -crf 24)
elif works libopenh264; then
  VIDEO_CODEC=(-c:v libopenh264 -b:v 2M)
else
  VIDEO_CODEC=(-c:v mpeg4 -q:v 3)
fi
echo "test videos: ${VIDEO_CODEC[*]}" >&2

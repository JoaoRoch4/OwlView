#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# Sourced by the tours' media scripts: VIDEO_CODEC, the encoder arguments
# for the test videos. H.264 (libx264) where this FFmpeg has it; Fedora's
# ffmpeg-free, the cloud's since the workflows run in a fedora:rawhide
# container (docs/ci-fedora.md), leaves it out for its patents, and then
# FFmpeg's own MPEG-4 Part 2 encoder, which every FFmpeg has and the app's
# FFmpeg plays. Checked by encoding a frame: a listed encoder can still be a
# stub that fails when it runs (ffmpeg-free's libopenh264 without Cisco's
# library).
if ffmpeg -hide_banner -loglevel error -f lavfi -i testsrc2=size=64x64 \
  -frames:v 1 -c:v libx264 -f null - 2>/dev/null; then
  VIDEO_CODEC=(-c:v libx264 -preset veryfast -crf 24)
else
  VIDEO_CODEC=(-c:v mpeg4 -q:v 3)
fi

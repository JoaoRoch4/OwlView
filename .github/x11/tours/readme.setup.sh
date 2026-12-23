#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
#
# The readme tour's media and settings (run.sh runs it before the app):
# media.sh's test patterns give way to generated clips that read well in the
# README's screenshots (fractals, gradients, the game of life), songs with
# tags, pictures and a long strip; the app in Brazilian Portuguese.
#
#   .github/x11/tours/readme.setup.sh <home>
set -euo pipefail

home=$1
rm -f "$home"/Movies/landscape.mp4 "$home"/DCIM/portrait.mp4 \
  "$home"/Download/clip.gif "$home"/Pictures/photo.png "$home"/Music/tone.m4a
mkdir -p "$home/Movies/Natureza" "$home/Movies/Fractais" \
  "$home/Music/Sintetizador" "$home/Pictures/Fractais" \
  "$home/Pictures/Webtoon" "$home/DCIM/Camera" "$home/Download"

make() {
  ffmpeg -hide_banner -loglevel error -y "$@"
}
# VIDEO_CODEC: H.264, or MPEG-4 where FFmpeg has no H.264 encoder.
. "$(dirname "$0")/../videocodec.sh"
# video <file> <lavfi source> [seconds]: the video with a quiet tone.
video() {
  make -f lavfi -i "$2" -f lavfi -i sine=frequency=220:sample_rate=48000 \
    -t "${3:-8}" "${VIDEO_CODEC[@]}" -pix_fmt yuv420p \
    -c:a aac -b:a 64k -shortest "$1"
}
video "$home/Movies/Fractais/Mandelbrot.mp4" \
  "mandelbrot=size=1280x720:rate=25"
video "$home/Movies/Fractais/Mandelbrot profundo.mp4" \
  "mandelbrot=size=1280x720:rate=25:start_scale=0.0005:end_scale=0.00001:start_x=-0.743643887037158704752191506114774:start_y=-0.131825904205311970493132056385139"
video "$home/Movies/Fractais/Autômato celular.mp4" \
  "cellauto=size=1280x720:rule=110:rate=25,lutrgb=r=val*0.6:g=val*0.9:b=val"
video "$home/Movies/Natureza/Aurora.mp4" \
  "gradients=size=1280x720:c0=0x0b3d2e:c1=0x2ec27e:c2=0x6a3fb5:c3=0x0a1a40:speed=0.02:rate=25"
video "$home/Movies/Natureza/Pôr do sol.mp4" \
  "gradients=size=1280x720:c0=0xff7e5f:c1=0xfeb47b:c2=0x6a3093:c3=0x1e1e3f:speed=0.015:rate=25"
video "$home/Movies/Natureza/Oceano.mp4" \
  "gradients=size=720x1280:c0=0x001f3f:c1=0x0074d9:c2=0x7fdbff:c3=0x39cccc:speed=0.02:rate=25"
video "$home/Movies/Jogo da vida.mp4" \
  "life=size=640x360:mold=10:rate=25:ratio=0.1:death_color=#2b0f3a:life_color=#ff9e3d,scale=1280x720:flags=neighbor"
video "$home/DCIM/Camera/VID_20261120_101500.mp4" "testsrc2=size=1920x1080:rate=30" 5

# song <file, no extension> <title> <expression>: 20 s of music with its
# tags, an MP3, or an M4A where this FFmpeg has no MP3 encoder (vcpkg's has
# none, and the tour stopped here on 2026-12-23).
if ffmpeg -hide_banner -encoders 2>/dev/null | grep -w libmp3lame >/dev/null; then
  SONG=(-c:a libmp3lame -q:a 6) SONG_EXT=mp3
else
  SONG=(-c:a aac -b:a 96k) SONG_EXT=m4a
fi
song() {
  make -f lavfi -i "aevalsrc=$3:s=44100:d=20" "${SONG[@]}" \
    -metadata title="$2" -metadata artist="Oscilador" -metadata album="Ondas" \
    "$1.$SONG_EXT"
}
song "$home/Music/Sintetizador/01 Lá maior" "Lá maior" \
  "0.3*sin(2*PI*440*t)+0.2*sin(2*PI*554.37*t)+0.2*sin(2*PI*659.25*t)"
song "$home/Music/Sintetizador/02 Batimento" "Batimento" \
  "0.4*sin(2*PI*220*t)*sin(2*PI*2*t)"
song "$home/Music/Sintetizador/03 Sirene" "Sirene" \
  "0.4*sin(2*PI*(300+200*sin(2*PI*0.5*t))*t)"

# picture <file> <lavfi source>: one frame.
picture() {
  make -f lavfi -i "$2" -frames:v 1 "$1"
}
picture "$home/Pictures/Fractais/Mandelbrot.png" "mandelbrot=size=1600x1200:start_scale=1.2"
picture "$home/Pictures/Fractais/Espiral.jpg" \
  "mandelbrot=size=1200x1600:start_scale=0.003:start_x=-0.7453:start_y=0.1127,hue=h=200"
picture "$home/Pictures/Fractais/Regra 30.png" \
  "cellauto=size=1200x1200:rule=30:full=1:start_full=1,lutrgb=r=val*0.3:g=val*0.7:b=val"
picture "$home/Pictures/Gradiente.webp" \
  "gradients=size=1600x900:c0=0x8e2de2:c1=0x4a00e0:c2=0xf000ff:c3=0x00dbde:seed=7"
picture "$home/DCIM/Camera/IMG_20261120_101200.jpg" "testsrc2=size=1600x1200"
picture "$home/DCIM/Camera/IMG_20261120_101230.jpg" \
  "gradients=size=1200x1600:c0=0xf7971e:c1=0xffd200:c2=0x21d4fd:c3=0xb721ff:seed=3"
picture "$home/Pictures/Webtoon/Tira longa.png" \
  "gradients=size=720x6000:c0=0x141e30:c1=0x243b55:c2=0xff6a00:c3=0xee0979:seed=11"

# Pictures newest, videos and songs older: the Linux build's FrameGrabber is
# a stub (no video thumbnails off Android), so the pictures, which have
# theirs, lead "For you" (newest first).
find "$home/Movies" "$home/Music" "$home/DCIM" "$home/Download" -type f \
  \( -name '*.mp4' -o -name '*.mp3' -o -name '*.m4a' \) -exec touch -d '-30 days' {} +

# Brazilian Portuguese (Preferences: prefs/language), in --scratch's file
# (under the organization main.cpp sets: Rocha since OwlView 0.0.1, until then
# QtProject).
conf="${XDG_CONFIG_HOME:-$home/.config}/Rocha"
mkdir -p "$conf"
printf '[prefs]\nlanguage=pt_BR\n' >"$conf/MediaPlayer Scratch.conf"

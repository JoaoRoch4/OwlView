#!/bin/sh
# Makes the small media files the owl::fileinfo tests read
# (tst_fileinfovideo), each one second of FFmpeg's test patterns, so the
# readers meet files whose every field is known. Run from this folder with
# any FFmpeg that has libopenh264, libopus, libmp3lame and aac (Fedora's
# ffmpeg-free has them); the outputs are committed, so the cloud never runs
# this. Every flag is explained once, where it first appears.
set -eu
cd "$(dirname "$0")"

# -y: overwrite without asking. -hide_banner -loglevel error: quiet.
FF="ffmpeg -y -hide_banner -loglevel error"
# Every output is capped too: -fs 2M stops writing at 2 MB, so a mistake
# (an input with no end) can never fill the disk.
CAP="-fs 2M"
# -f lavfi -i <filter>: an input made by a filter, not read from a file.
# testsrc2 draws a moving pattern; size and rate are the picture's.
# 24000/1001 is NTSC film (23.976 fps). sine is a 440 Hz tone.
# -t 1 before -i: that input lasts one second (after -i it would bind to
# the next input or the output, and a pattern with no end runs forever).
VIDEO="-t 1 -f lavfi -i testsrc2=size=96x54:rate=24000/1001"
TONE="-t 1 -f lavfi -i sine=frequency=440:sample_rate=48000"

# 1. h264_sdr.mp4: H.264 in MP4 with SDR colour (BT.709, limited range),
# AAC audio and the movie tags a window shows.
# -c:v libopenh264: the H.264 encoder; -pix_fmt yuv420p: 8-bit 4:2:0.
# libopenh264 writes no colour description, so the h264_metadata bitstream
# filter (-bsf:v) writes it into the stream's SPS: 1 is BT.709 for the
# primaries, the transfer and the matrix, and range 0 is limited (TV).
# -metadata key=value: a container tag.
$FF $VIDEO $TONE -c:v libopenh264 -pix_fmt yuv420p \
  -bsf:v h264_metadata=colour_primaries=1:transfer_characteristics=1:matrix_coefficients=1:video_full_range_flag=0 \
  -c:a aac -b:a 64k \
  -metadata title="Test pattern" -metadata artist="OwlView tests" \
  -metadata comment="Made by make.sh" -metadata copyright="CC0" \
  $CAP h264_sdr.mp4

# HDR10, Dolby Vision, a display matrix and a 360° video come from FFmpeg's
# FATE suite instead (tests/data/media/fate.cmake): its command line can't
# write a mastering display or a Dolby Vision record.

# 3. tracks.mkv: two audio tracks, two subtitles (one forced), chapters and
# an attachment, each with its language and title.
# -map N: take input N's streams, in this order.
# -metadata:s:a:0 language=por: a tag on the first audio stream.
# -disposition:s:0 forced: the first subtitle is forced.
# -map_chapters 3: the chapters of input 3 (an FFMETADATA file).
# -attach <file> with -metadata:s:t mimetype=: a file inside the container.
cat > chapters.txt <<'EOF'
;FFMETADATA1
[CHAPTER]
TIMEBASE=1/1000
START=0
END=500
title=Opening
[CHAPTER]
TIMEBASE=1/1000
START=500
END=1000
title=Ending
EOF
cat > subs.srt <<'EOF'
1
00:00:00,000 --> 00:00:00,900
Teste
EOF
printf 'attachment\n' > notes.txt
$FF $VIDEO $TONE $TONE -f ffmetadata -i chapters.txt -i subs.srt -i subs.srt \
  -map 0 -map 1 -map 2 -map 4 -map 5 -map_chapters 3 \
  -c:v libopenh264 -pix_fmt yuv420p -c:a:0 libopus -c:a:1 aac -c:s srt \
  -metadata:s:a:0 language=por -metadata:s:a:0 title="Dublado" \
  -metadata:s:a:1 language=eng -metadata:s:a:1 title="Original" \
  -metadata:s:s:0 language=por -metadata:s:s:1 language=eng \
  -disposition:a:0 default -disposition:a:1 original \
  -disposition:s:0 forced -disposition:s:1 0 \
  -attach notes.txt -metadata:s:t mimetype=text/plain \
  $CAP tracks.mkv
rm -f chapters.txt subs.srt notes.txt

# 4. bare.mp4: H.264 with nothing but the picture: no audio, no tags, no
# colour description. -map_metadata -1: drop every tag.
# -fflags +bitexact -flags:v +bitexact: no "encoder" tag either.
$FF $VIDEO -c:v libopenh264 -pix_fmt yuv420p -an -map_metadata -1 \
  -fflags +bitexact -flags:v +bitexact \
  $CAP bare.mp4

# 5. cover.mp3: an MP3 with a PNG cover. FFmpeg shows the cover as a video
# stream marked attached_pic: it is audio, and the video reader must say it
# has no video, only a cover.
# -frames:v 1: one picture. -disposition:v attached_pic: mark it the cover.
# -id3v2_version 3: the tag version most players read.
$FF $TONE -f lavfi -i testsrc2=size=64x64 -frames:v 1 \
  -map 0 -map 1 -c:a libmp3lame -b:a 64k -c:v png \
  -disposition:v attached_pic -id3v2_version 3 \
  -metadata title="Tone" \
  $CAP cover.mp3

# 6. long.mp4: 12 s to play from a slow web server (tst_streambuffer), a
# keyframe a second (-g 25), its index at the end, as most MP4s have it.
$FF -f lavfi -i testsrc2=size=160x90:rate=25:duration=12 -c:v libx264 \
  -preset slow -crf 30 -g 25 -bf 0 -pix_fmt yuv420p -map_metadata -1 \
  -fflags +bitexact long.mp4

# 7. pair_video.mp4 and pair_audio.mp4: a picture and its sound apart, as
# YouTube gives HD (tst_mp4pair, tst_streambuffer). +dash+global_sidx: a
# fragmented MP4 whose head lists its pieces; the picture's start at a
# keyframe (3 s), the sound's last 5 s.
$FF -f lavfi -i testsrc2=size=320x180:rate=15:duration=12 -c:v libx264 \
  -preset veryslow -crf 34 -g 45 -an -map_metadata -1 \
  -movflags +dash+frag_keyframe+global_sidx+default_base_moof pair_video.mp4
$FF -f lavfi -i sine=440:duration=12 -ac 1 -c:a aac -b:a 32k -vn \
  -map_metadata -1 -movflags +dash+global_sidx -frag_duration 5000000 \
  pair_audio.mp4

# 8. still.mp4 and lone.mp4: a song with a picture that never changes, as the
# same frame 25 times a second (what YouTube makes) and as a single frame
# (tst_stillpicture). -loop 1: the picture again and again.
$FF -f lavfi -i mandelbrot=size=320x320:rate=1 -frames:v 1 art.png
$FF -loop 1 -framerate 25 -i art.png -f lavfi -i sine=440 -t 8 \
  -c:v libx264 -g 50 -pix_fmt yuv420p -c:a aac -b:a 16k -map_metadata -1 \
  -fflags +bitexact still.mp4
$FF -i art.png -f lavfi -i sine=440:duration=8 -c:v libx264 \
  -pix_fmt yuv420p -c:a aac -b:a 16k -map_metadata -1 -fflags +bitexact lone.mp4
rm -f art.png

ls -l h264_sdr.mp4 tracks.mkv bare.mp4 cover.mp3 long.mp4 pair_*.mp4 still.mp4 lone.mp4

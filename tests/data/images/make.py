#!/usr/bin/env python3
# The pictures of tst_owlimage: a 640 x 480 picture of 160-px coloured blocks
# (blocks.ppm, not kept), then each format from it. Run from this folder:
#   python3 make.py
import struct, subprocess, zlib

W, H, B = 640, 480, 160


def color(x, y):
    c, r = x // B, y // B
    return ((c * 60 + 20) % 256, (r * 80 + 20) % 256, 128)


with open("blocks.ppm", "wb") as f:
    f.write(b"P6 %d %d 255\n" % (W, H))
    f.write(bytes(v for y in range(H) for x in range(W) for v in color(x, y)))


def run(*args):
    subprocess.run(args, check=True, capture_output=True)


run("convert", "blocks.ppm", "-define", "png:exclude-chunks=date,time", "blocks.png")
run("convert", "blocks.ppm", "-interlace", "PNG",
    "-define", "png:exclude-chunks=date,time", "blocks-interlaced.png")
run("ffmpeg", "-y", "-i", "blocks.png", "-c:v", "libwebp", "-lossless", "1",
    "blocks.webp")
run("ffmpeg", "-y", "-i", "blocks.png", "-c:v", "libaom-av1", "-still-picture",
    "1", "-crf", "4", "-pix_fmt", "yuv444p", "-frames:v", "1", "blocks.avif")
run("ffmpeg", "-y", "-i", "blocks.png", "-c:v", "libjxl", "-distance", "0",
    "-frames:v", "1", "blocks.jxl")

# blocks.png with an eXIf chunk (EXIF orientation 6) before its IDAT.
tiff = b"II*\0" + struct.pack("<IH", 8, 1) + struct.pack(
    "<HHIHH", 0x0112, 3, 1, 6, 0) + struct.pack("<I", 0)
png = open("blocks.png", "rb").read()
chunk = struct.pack(">I", len(tiff)) + b"eXIf" + tiff + struct.pack(
    ">I", zlib.crc32(b"eXIf" + tiff))
at = png.index(b"IDAT") - 4
open("blocks-exif6.png", "wb").write(png[:at] + chunk + png[at:])

subprocess.run(["rm", "blocks.ppm"], check=True)

# spin.gif, spin.webp, spin.avif: three 64 x 64 frames of 100 ms (Task 5).
# The second is the first with a 32 x 32 green square in the top-left corner,
# so GIF and WebP store it as that rectangle alone and a decoder has to lay
# it over the first; the third is all blue.
from PIL import Image  # noqa: E402

RED, GREEN, BLUE = (220, 30, 30), (30, 200, 30), (30, 30, 220)
first = Image.new("RGB", (64, 64), RED)
second = first.copy()
second.paste(GREEN, (0, 0, 32, 32))
third = Image.new("RGB", (64, 64), BLUE)
frames = [first, second, third]
frames[0].save("spin.gif", save_all=True, append_images=frames[1:],
               duration=100, loop=0, optimize=False)
frames[0].save("spin.webp", save_all=True, append_images=frames[1:],
               duration=100, loop=0, lossless=True, minimize_size=True)
frames[0].save("spin.avif", save_all=True, append_images=frames[1:],
               duration=100, loop=0, quality=100)
# still.gif: one frame, a still picture; zero.gif: two frames with a 0 ms
# delay, which a viewer shows at 100 ms as browsers do.
first.save("still.gif")
frames[0].save("zero.gif", save_all=True, append_images=[third], duration=0,
               loop=0)

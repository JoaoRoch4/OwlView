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

# The GIFs Pillow can't be told to write as they are, written byte by byte
# (giflib's cases): every frame's rectangle, disposal and transparent colour
# are exactly these. The palette is red, green, blue and a fourth colour the
# frames use as transparent.
PALETTE = bytes(RED + GREEN + BLUE + (0, 0, 0))


def lzw(indexes):
    # LZW with a 2-bit code size that never grows its table: a clear code
    # before every two pixels keeps every code 3 bits wide.
    bits, count = 0, 0
    out = bytearray()

    def put(code):
        nonlocal bits, count
        bits |= code << count
        count += 3
        while count >= 8:
            out.append(bits & 0xFF)
            bits >>= 8
            count -= 8

    for i, index in enumerate(indexes):
        if i % 2 == 0:
            put(4)  # clear
        put(index)
    put(5)  # end of information
    if count:
        out.append(bits & 0xFF)
    blocks = bytearray([2])  # the minimum code size
    for at in range(0, len(out), 255):
        part = out[at:at + 255]
        blocks += bytes([len(part)]) + part
    return bytes(blocks + b"\0")


def frame(left, top, width, height, pixel, disposal, transparent=None,
          interlaced=False):
    flags = disposal << 2 | (1 if transparent is not None else 0)
    control = b"\x21\xF9\x04" + bytes([flags]) + struct.pack(
        "<H", 10) + bytes([transparent or 0]) + b"\0"
    rows = list(range(height))
    if interlaced:  # the four passes: rows 0, 4, 2 and 1 apart
        rows = [y for start, step in ((0, 8), (4, 8), (2, 4), (1, 2))
                for y in range(start, height, step)]
    data = [pixel(x, y) for y in rows for x in range(width)]
    descriptor = b"\x2C" + struct.pack("<HHHH", left, top, width, height) + \
        bytes([0x40 if interlaced else 0])
    return control + descriptor + lzw(data)


def gif(name, width, height, frames):
    loop = b"\x21\xFF\x0BNETSCAPE2.0\x03\x01\x00\x00\x00"
    screen = b"GIF89a" + struct.pack("<HH", width, height) + b"\xF1\0\0"
    with open(name, "wb") as f:
        f.write(screen + PALETTE + loop + b"".join(frames) + b"\x3B")


# A red frame; a green 32-px square over its top-left corner that the next
# frame first clears (disposal 2) or puts back as it was (disposal 3); a blue
# square in the bottom-right corner whose left half is transparent.
for name, disposal in (("dispose-background.gif", 2),
                       ("dispose-previous.gif", 3)):
    gif(name, 64, 64, [
        frame(0, 0, 64, 64, lambda x, y: 0, 1),
        frame(0, 0, 32, 32, lambda x, y: 1, disposal),
        frame(32, 32, 32, 32, lambda x, y: 3 if x < 16 else 2, 1,
              transparent=3),
    ])
# One frame stored interlaced: the top half red, the bottom half blue.
gif("interlaced.gif", 16, 16,
    [frame(0, 0, 16, 16, lambda x, y: 0 if y < 8 else 2, 0, interlaced=True)])

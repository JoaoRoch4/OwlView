# tst_owlimage's pictures

All are one 640 × 480 picture of 160-px coloured blocks (block (c, r) is
`((c·60 + 20) mod 256, (r·80 + 20) mod 256, 128)`), in the formats Qt can't
write. `make.py` makes them again (ImageMagick's `convert` and an `ffmpeg`
with libwebp, libaom and libjxl):

```sh
python3 make.py
```

| File | How |
|---|---|
| `blocks.png` | `convert blocks.ppm blocks.png` (a 4-bit palette) |
| `blocks-interlaced.png` | `convert blocks.ppm -interlace PNG …` (Adam7) |
| `blocks-exif6.png` | `blocks.png` with an `eXIf` chunk, orientation 6, before its IDAT |
| `blocks.webp` | `ffmpeg … -c:v libwebp -lossless 1` |
| `blocks.avif` | `ffmpeg … -c:v libaom-av1 -still-picture 1 -crf 4 -pix_fmt yuv444p` (lossy) |
| `blocks.jxl` | `ffmpeg … -c:v libjxl -distance 0` (lossless) |

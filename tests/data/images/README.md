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
| `spin.gif`, `spin.webp`, `spin.avif` | three 64 × 64 frames of 100 ms by Pillow (red; a green corner over it; blue) |
| `still.gif`, `zero.gif` | one frame; two frames with a 0 ms delay |
| `dispose-background.gif`, `dispose-previous.gif` | written byte by byte by `make.py`: a green square whose disposal clears it or puts back what was under it, then a blue square half transparent |
| `interlaced.gif` | one interlaced 16 × 16 frame, top half red, bottom half blue |
| `quads.svg` | written by hand: four 50-px squares in the blocks' colours, the bottom-right one a linear gradient |
| `spin.svg` | written by hand: a square turned by an `<animateTransform>` (an animated SVG) |

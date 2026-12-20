# Real media for the X11 `real` tour

Pictures and videos of real scenes for the thumbnails' tour (the user,
2026-12-20: "Faz o upload dessas mídias no repositório e testa no X11 de
lá"), copied into the app's media folders by `tours/real.setup.sh`.

| Files | Source | License |
|---|---|---|
| `*-detection.mp4`, `classroom.mp4` and their `*-still1.jpg` | [intel-iot-devkit/sample-videos](https://github.com/intel-iot-devkit/sample-videos) (commit 5797889) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), © Intel Corporation |
| `starry-night.jpg` | Vincent van Gogh, *The Starry Night* (1889), via [opencv/opencv](https://github.com/opencv/opencv) `samples/data` | Public domain (the painting) |

Changes: each video was cut to 4 s from a quarter of the way in, scaled to
640 px wide, re-encoded in H.264 (CRF 30) and its sound removed; each still is
the frame at 65% of the original video, scaled to 960 px wide (JPEG).

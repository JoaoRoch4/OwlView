// SPDX-License-Identifier: BSD-3-Clause

#ifndef LONGPICTURE_H
#define LONGPICTURE_H

namespace owl::media::playback {

/** How many times its width a picture's height is, at least, to be long. */
inline constexpr int kLongRatio = 2;

/**
 * Whether a picture of this shape (width over height) is long: a comic's or a
 * webtoon's strip, twice as tall as wide or more. The reader scrolls it at
 * the screen's width (ComicView) and the masonry draws it in strips at the
 * tile's width (LongPicture, the user, 2026-12-20: "Deixa nitido no
 * mosaico"); an unknown shape (0) is not long.
 */
constexpr bool isLongAspect(double aspect) {
  return aspect > 0 && aspect * kLongRatio <= 1.0;
}

static_assert(isLongAspect(0.5));
static_assert(isLongAspect(0.05));
static_assert(!isLongAspect(0.6));
static_assert(!isLongAspect(0));
static_assert(!isLongAspect(-1));

}  // namespace owl::media::playback

#endif  // LONGPICTURE_H

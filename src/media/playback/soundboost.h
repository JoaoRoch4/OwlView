// SPDX-License-Identifier: BSD-3-Clause

#ifndef SOUNDBOOST_H
#define SOUNDBOOST_H

namespace owl::media::playback {

/**
 * Everything the player plays from now on, what is playing included, is
 * decibels louder (Preferences::soundBoost; 0 for as it is) and never clips
 * (BoostLimiter). Qt's volume stops at 100 %, so it is done in the app's own
 * FFmpeg (the user, 2026-12-23: "Pelo ffmpeg"), in the last step before the
 * sound goes to Android: the port's 0060-swresample-output-tap.patch hands each
 * converted buffer over. Off Android there is another FFmpeg, and it does
 * nothing.
 */
void applySoundBoost(double decibels);

}  // namespace owl::media::playback

#endif  // SOUNDBOOST_H

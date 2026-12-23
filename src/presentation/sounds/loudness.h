// SPDX-License-Identifier: BSD-3-Clause

#ifndef LOUDNESS_H
#define LOUDNESS_H

#include "opusfile.h"

namespace owl::presentation::sounds {

/**
 * The sounds' common loudness (the user, 2026-12-23: "Equaliza os soms pelo
 * app"), in dB below full scale: their files come from different authors,
 * each as loud as its author made it.
 */
inline constexpr double kLoudness = -20.0;
/** How high a sample may go when a sound is made louder, in the same dB. */
inline constexpr double kHighestPeak = -1.0;
/**
 * The ear adds up a sound over about this long, so a sound is as loud as its
 * loudest stretch of it, whatever its length.
 */
inline constexpr int kLoudnessMs = 50;

/** How loud pcm's loudest kLoudnessMs is, in dB; -infinity for silence. */
double loudnessOf(const Pcm& pcm);

/**
 * Brings pcm to kLoudness. One too short and sharp for it (a click) stops
 * where its peak reaches kHighestPeak: nothing is clipped. Silence stays.
 */
void level(Pcm& pcm);

}  // namespace owl::presentation::sounds

#endif  // LOUDNESS_H

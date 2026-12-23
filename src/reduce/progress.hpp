// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/progress.hpp), adapted for the app.

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace vreduce {

/** The pipeline stage an error comes from. */
enum class Stage { input, decode, scale, encode, mux };

/**
 * One progress report: seconds converted, source duration, speed against
 * real time over the last interval, frames per second encoded, and bytes
 * written so far.
 */
struct Progress {
  double pos;
  double dur;
  double speed;
  double fps;
  std::int64_t bytes;
};

/**
 * `cancelled` marks a stop requested by the caller rather than a failure;
 * `fits` a source the hardware decoder plays already, left alone.
 */
struct Error {
  Stage stage;
  std::string message;
  bool cancelled = false;
  bool fits = false;
};

/**
 * Where a conversion's time went, in seconds: each stage at work, waits for
 * the others left out, and the scaler waiting for the encoder. The stages
 * run at once: the longest is what the whole waits for.
 */
struct Timing {
  double decode = 0;
  double deinterlace = 0;
  double scale = 0;
  double encoder = 0;
  std::int64_t frames = 0;
  std::int64_t scenes = 0; /**< Keyframes asked for where one started. */
};

/**
 * A finished conversion: the output path, seconds converted, the average
 * speed against real time and where the time went.
 */
struct Summary {
  std::string out;
  double dur;
  double speed;
  Timing timing{};
};

std::string_view name(Stage s);

}  // namespace vreduce

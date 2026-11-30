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
 * A finished conversion: the output path, seconds converted and the average
 * speed against real time.
 */
struct Summary {
  std::string out;
  double dur;
  double speed;
};

std::string_view name(Stage s);

}  // namespace vreduce

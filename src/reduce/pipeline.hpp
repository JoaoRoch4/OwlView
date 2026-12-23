// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/pipeline.hpp and src/job.hpp),
// adapted for the app.

#pragma once

#include <expected>
#include <functional>
#include <memory>
#include <stop_token>
#include <string>

#include "input.hpp"
#include "probe.hpp"
#include "progress.hpp"

namespace vreduce {

/**
 * A local conversion, quality first: the source (read through `reader`;
 * `name` is its file name, a hint for the format probe) into `out`, an MP4
 * whose short side is at most `max_short` (1080: 1920x1080).
 */
struct Job {
  std::unique_ptr<Reader> reader;
  std::string name;
  std::string out;
  int max_short = 1080;
  /** Of the phone's eight cores; the scaler's and the encoder's share. */
  int decode_threads = 6;
};

using ProgressFn = std::function<void(const Progress&)>;
/** What the source is and what it becomes, once it is open. */
using PlanFn = std::function<void(const VideoInfo&, const OutputPlan&)>;

/**
 * Converts job's source into job.out: five threads (input, decode, scale into
 * the encoder, encoder drain, mux on the calling thread) joined by bounded
 * queues. Progress comes about once a second, from the calling thread. An
 * interlaced source comes out progressive, each of its moments a frame while
 * that is within 60 fps. A progressive source the hardware decoder plays
 * already is left alone (Error{.fits}). A
 * stop request ends it with Error{.cancelled = true} and a partial file. An
 * input that ends more than 0.5 s short of its duration is an input error.
 */
std::expected<Summary, Error> reduce(Job job, const PlanFn& plan,
                                     const ProgressFn& progress,
                                     const std::stop_token& stop);

}  // namespace vreduce

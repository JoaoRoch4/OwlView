// SPDX-License-Identifier: MIT

#pragma once

#include <expected>
#include <memory>
#include <vector>

#include "av.hpp"
#include "progress.hpp"

struct AVFilterContext;
struct AVFilterGraph;

namespace vreduce {

/**
 * Interlaced frames (two moments in alternate lines) into whole progressive
 * ones, by FFmpeg's bwdif (the user, 2026-12-23: "a redução hoje em dia ela
 * deixa entrelaçado o vídeo", "com pixel progressivo"). Scaled as they were,
 * the two moments stayed in the picture for good, as lines or as a ghost.
 * Frames not marked interlaced pass untouched.
 *
 * On Android libavfilter is opened on the first use: it is in the APK for
 * yt-dlp's ffmpeg, and linked it would load at every start of the app.
 */
class Deinterlacer {
 public:
  /**
   * For frames like `like`, their times in `time_base`. With `every_field`
   * each of the two moments is a frame of its own: twice the rate, and the
   * motion as smooth as it was filmed.
   */
  static std::expected<Deinterlacer, Error> open(const AVFrame& like,
                                                 AVRational time_base,
                                                 bool every_field,
                                                 int threads = 4);

  /**
   * One frame in (nullptr: the end), those ready out, a frame behind. Theirs
   * is frame->time_base, not the source's.
   */
  std::expected<std::vector<Frame>, Error> run(const AVFrame* frame);

  /** Whether frame is of the size and format this one was opened for. */
  bool takes(const AVFrame& frame) const {
    return frame.width == width_ && frame.height == height_ &&
           frame.format == format_;
  }

 private:
  struct Free {
    void operator()(AVFilterGraph* graph) const;
  };
  std::unique_ptr<AVFilterGraph, Free> graph_;
  AVFilterContext* in_ = nullptr;
  AVFilterContext* out_ = nullptr;
  int width_ = 0;
  int height_ = 0;
  int format_ = -1;
};

}  // namespace vreduce

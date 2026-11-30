// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/input.hpp), adapted for the app: a
// source the app reads itself (local files and content:// URIs, through
// QFile), in place of the URLs, headers and reconnects of its stream mode.

#pragma once

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>

#include "av.hpp"
#include "probe.hpp"
#include "progress.hpp"

namespace vreduce {

/**
 * The bytes of a source, read by the caller's means; FFmpeg calls these on
 * the input thread.
 */
class Reader {
 public:
  virtual ~Reader() = default;
  /** Up to `size` bytes at the current position: 0 at the end, < 0 on error. */
  virtual int read(std::uint8_t* data, int size) = 0;
  /**
   * As fseek (SEEK_SET, SEEK_CUR, SEEK_END): the new position, < 0 on error.
   */
  virtual std::int64_t seek(std::int64_t offset, int whence) = 0;
  /** The size in bytes; < 0 when unknown. */
  virtual std::int64_t size() = 0;
};

/** One packet of the video or the audio stream. */
struct Demuxed {
  Packet packet;
  bool video;
};

/**
 * A demuxed source: the best video stream and, when there is one, the best
 * audio stream. A stop request interrupts any wait at once (AVERROR_EXIT).
 */
class Input {
 public:
  /** `name` is the source's file name, a hint for the format probe. */
  static std::expected<Input, Error> open(std::unique_ptr<Reader> reader,
                                          const std::string& name,
                                          std::stop_token stop = {});

  const VideoInfo& video() const { return info_; }
  const AVCodecParameters* video_params() const;
  AVRational video_time_base() const;
  /** nullptr when the source has no audio. */
  const AVCodecParameters* audio_params() const;
  AVRational audio_time_base() const;

  /** The next video or audio packet; nullopt at the end of the input. */
  std::expected<std::optional<Demuxed>, Error> read();

 private:
  struct Close {
    void operator()(AVFormatContext* f) const { avformat_close_input(&f); }
  };
  struct FreeIo {
    void operator()(AVIOContext* io) const;
  };
  /**
   * Destroyed bottom up: the format context, then its I/O, then the reader
   * and the stop token both point at. Heap-held, so the pointers FFmpeg keeps
   * stay valid across moves.
   */
  std::unique_ptr<Reader> reader_;
  std::unique_ptr<std::stop_token> stop_;
  std::unique_ptr<AVIOContext, FreeIo> io_;
  std::unique_ptr<AVFormatContext, Close> fmt_;
  int video_ = -1, audio_ = -1;
  VideoInfo info_{};
};

}  // namespace vreduce

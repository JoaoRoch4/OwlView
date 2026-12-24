// SPDX-License-Identifier: BSD-3-Clause

#include "framestats.h"

#include <algorithm>
#include <cmath>

namespace owl::media::stats {

namespace {

constexpr qint64 kNsPerSecond = 1'000'000'000;
constexpr double kNsPerMs = 1e6;
/** Two frames further apart than this in the video: a seek, not a loss. */
constexpr qint64 kSeekUs = 1'000'000;

/** Whether a frame at next_us is the video going on from one at last_us. */
bool follows(qint64 last_us, qint64 next_us) {
  if (last_us < 0 || next_us < 0) return true;  // They don't say.
  return next_us > last_us && next_us - last_us <= kSeekUs;
}

}  // namespace

void FrameStats::restart() {
  const owl::core::MutexLocker lock(&mutex_);
  decoded_ = 0;
  lost_ = 0;
  waiting_ = false;
  waiting_us_ = -1;
  drawn_ns_ = -1;
  next_ = 0;
  count_ = 0;
}

void FrameStats::setPlaying(bool playing) {
  const owl::core::MutexLocker lock(&mutex_);
  if (playing == playing_) return;
  playing_ = playing;
  drawn_ns_ = -1;
}

void FrameStats::setTarget(double frame_ms, double refresh_ms) {
  const owl::core::MutexLocker lock(&mutex_);
  target_ms_ = frame_ms;
  if (refresh_ms <= 0) {
    late_ms_ = 1.5 * frame_ms;
    return;
  }
  // The refreshes it may take, a hair short of one too many (59.94 fps on
  // 60 Hz is one each), and half of one more for the clock.
  const double refreshes = std::ceil(frame_ms / refresh_ms - 0.05);
  late_ms_ = frame_ms > 0 ? (refreshes + 0.5) * refresh_ms : 0;
}

void FrameStats::decoded(qint64 start_us) {
  const owl::core::MutexLocker lock(&mutex_);
  if (playing_) {
    ++decoded_;
    if (waiting_ && follows(waiting_us_, start_us)) ++lost_;
  }
  waiting_ = true;
  waiting_us_ = start_us;
}

void FrameStats::synced(qint64 now_ns) {
  const owl::core::MutexLocker lock(&mutex_);
  if (!waiting_) return;
  waiting_ = false;
  if (!playing_) return;
  if (drawn_ns_ >= 0) {
    stayed_ns_[next_] = now_ns - drawn_ns_;
    next_ = (next_ + 1) % stayed_ns_.size();
    count_ = std::min(count_ + 1, kKept);
  }
  drawn_ns_ = now_ns;
}

qint64 FrameStats::newest(int i) const {
  const std::size_t size = stayed_ns_.size();
  return stayed_ns_[(next_ + size - 1 - static_cast<std::size_t>(i)) % size];
}

FrameStats::Counts FrameStats::counts(qint64 now_ns) const {
  const owl::core::MutexLocker lock(&mutex_);
  Counts counts{.decoded = decoded_, .lost = lost_};
  if (!playing_ || count_ == 0 || drawn_ns_ < 0) return counts;
  // The frame on the screen is still staying: it counts once it is late, or
  // a video that hangs would go on saying the rate it had.
  const qint64 staying = now_ns - drawn_ns_;
  qint64 spent = staying > 2 * newest(0) ? staying : 0;
  int frames = 0;
  while (frames < count_ && spent < kNsPerSecond) spent += newest(frames++);
  if (spent > 0) {
    counts.fps = static_cast<double>(frames) *
                 static_cast<double>(kNsPerSecond) / static_cast<double>(spent);
  }
  return counts;
}

FrameStats::Graph FrameStats::graph() const {
  const owl::core::MutexLocker lock(&mutex_);
  Graph graph{.count = count_,
              .target_ms = static_cast<float>(target_ms_),
              .late_ms = static_cast<float>(late_ms_)};
  for (int i = 0; i < count_; ++i) {
    graph.ms[static_cast<std::size_t>(count_ - 1 - i)] =
        static_cast<float>(static_cast<double>(newest(i)) / kNsPerMs);
  }
  return graph;
}

}  // namespace owl::media::stats

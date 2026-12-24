// SPDX-License-Identifier: MIT
// From VideoReducer (~/VideoReducer, src/pipeline.cpp), adapted for the app.

#include "pipeline.hpp"

#include <owl/async/registry.h>
#include <owl/async/thread.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>
#include <variant>

#include "decode.hpp"
#include "deinterlace.hpp"
#include "encode_mediacodec.hpp"
#include "input.hpp"
#include "mux.hpp"
#include "policy.hpp"
#include "probe.hpp"
#include "queue.hpp"
#include "scale.hpp"
#include "scenecut.hpp"

namespace vreduce {

namespace {

/** A packet or a frame through a thread of the pipeline, waits included. */
constexpr std::chrono::seconds kStepLimit{30};

using Clock = std::chrono::steady_clock;
using MuxItem =
    std::variant<EncodedPacket, Packet>;  // encoded video, or source audio

constexpr double max_fps = 60;
constexpr double early_end_tolerance_s = 0.5;
/**
 * Decoded frames waiting for the scaler: few, as a 4K frame is 12 MB and
 * Android's low-memory killer is what ends a long job on this phone.
 */
constexpr std::size_t max_frames = 3;

/** The first error from any thread wins and stops the others. */
class Failure {
 public:
  explicit Failure(std::stop_source& stop) : stop_(stop) {}
  void set(Error e) {
    {
      std::scoped_lock lock(mutex_);
      if (!error_) error_ = std::move(e);
    }
    stop_.request_stop();
  }
  std::optional<Error> get() {
    std::scoped_lock lock(mutex_);
    return error_;
  }

 private:
  std::stop_source& stop_;
  std::mutex mutex_;
  std::optional<Error> error_;
};

/** The threads each picture is scaled by. */
constexpr int kScaleThreads = 4;

double seconds_since(Clock::time_point t) {
  return std::chrono::duration<double>(Clock::now() - t).count();
}

}  // namespace

std::expected<Summary, Error> reduce(Job job, const PlanFn& on_plan,
                                     const ProgressFn& progress,
                                     const std::stop_token& stop) {
  // The stop source exists first, so a stop interrupts even the opening reads.
  std::stop_source stopper;
  std::stop_callback link(stop, [&] { stopper.request_stop(); });
  const std::stop_token tok = stopper.get_token();
  const auto cancelled = [] {
    return std::unexpected(Error{Stage::input, "cancelled", true});
  };

  auto in = Input::open(std::move(job.reader), job.name, tok);
  if (!in) {
    return stop.stop_requested() ? cancelled() : std::unexpected(in.error());
  }
  const VideoInfo info = in->video();
  // Both moments of an interlaced frame, when twice its rate is within what
  // comes out (25 and 29.97 frames: 50 and 59.94).
  const bool every_field = info.interlaced && 2 * info.fps <= max_fps + 0.5;
  const OutputPlan plan = plan_output(
      info.w, info.h, every_field ? 2 * info.fps : info.fps, job.max_short);
  if (on_plan) on_plan(info, plan);
  if (!info.interlaced && fits(info.w, info.h, info.fps)) {
    return std::unexpected(Error{Stage::input, "fits", false, true});
  }
  auto dec = Decoder::open(in->video_params(), job.decode_threads);
  if (!dec) return std::unexpected(dec.error());
  // The source's own range: a full one squeezed into the limited one lost a
  // seventh of its levels (the user, 2026-12-24: "ve porque o reducer ainda
  // produz faixa Limitada (TV)"), and a limited one stretched gains none.
  const bool full_range =
      is_full_range(in->video_params()->color_range,
                    static_cast<AVPixelFormat>(in->video_params()->format));
  auto enc = Encoder::open(plan, default_encoder_config(full_range));
  if (!enc) return std::unexpected(enc.error());
  auto mux = Muxer::open(job.out, plan.w, plan.h, plan.fps, full_range,
                         in->video_params(), in->audio_params(),
                         in->audio_time_base());
  if (!mux) return std::unexpected(mux.error());

  Failure failure(stopper);

  BoundedQueue<Packet> packets(8);
  BoundedQueue<Frame> frames(max_frames);
  BoundedQueue<MuxItem> mux_queue(64);
  std::atomic<int> mux_producers = 2;  // input (audio) and drain (video)
  auto producer_done = [&] {
    if (--mux_producers == 0) mux_queue.close();
  };
  std::atomic<double> first_video_s =
      0;  // set by the scale thread before its first submit
  const AVRational video_tb = in->video_time_base();
  Timing timing;  // Each field its thread's alone, read once they ended.

  auto input_thread =
      owl::async::thread<std::jthread>::create("reduce-read", [&] {
        const owl::async::Busy busy("read the video", kStepLimit);
        for (;;) {
          owl::async::heartbeat();
          auto r = in->read();
          if (!r) {
            if (!tok.stop_requested()) {  // an interrupted read is the stop,
                                          // not a failure
              failure.set(r.error());
            }
            break;
          }
          if (!*r) break;
          Demuxed d = std::move(**r);
          const bool ok =
              d.video ? packets.push(std::move(d.packet), tok)
                      : mux_queue.push(MuxItem{std::move(d.packet)}, tok);
          if (!ok) break;
        }
        packets.close();
        producer_done();
      });

  auto decode_thread =
      owl::async::thread<std::jthread>::create("reduce-decode", [&] {
        const owl::async::Busy busy("decode the video", kStepLimit);
        FrameRateCap cap(max_fps);
        std::int64_t index = 0;
        auto forward = [&](std::vector<Frame>& out) {
          for (Frame& f : out) {
            const double t =
                f->best_effort_timestamp != AV_NOPTS_VALUE
                    ? static_cast<double>(f->best_effort_timestamp) *
                          av_q2d(f->time_base)
                    : static_cast<double>(index) /
                          (plan.fps > 0 ? plan.fps : 30.0);
            ++index;
            if (cap.keep(t) && !frames.push(std::move(f), tok)) return false;
          }
          return true;
        };
        // Made at the first interlaced frame; every frame goes through it
        // from there, to keep their order.
        std::optional<Deinterlacer> whole;
        const auto deinterlace = [&](const AVFrame* f) {
          const auto from = Clock::now();
          auto out = whole->run(f);
          timing.deinterlace += seconds_since(from);
          if (!out) {
            failure.set(out.error());
            return false;
          }
          return forward(*out);
        };
        const auto pass = [&](std::vector<Frame>& decoded) {
          for (Frame& f : decoded) {
            f->time_base = video_tb;
            // Another size mid-way: what the old one held, then a new one.
            if (whole && !whole->takes(*f)) {
              if (!deinterlace(nullptr)) return false;
              whole.reset();
            }
            if (!whole && (f->flags & AV_FRAME_FLAG_INTERLACED) != 0) {
              auto made = Deinterlacer::open(*f, video_tb, every_field);
              if (!made) {
                failure.set(made.error());
                return false;
              }
              whole = std::move(*made);
            }
            if (whole) {
              if (!deinterlace(f.get())) return false;
              continue;
            }
            std::vector<Frame> one;
            one.push_back(std::move(f));
            if (!forward(one)) return false;
          }
          return true;
        };
        const auto decode = [&](const AVPacket* packet) {
          const auto from = Clock::now();
          auto out = dec->decode(packet);
          timing.decode += seconds_since(from);
          return out;
        };
        while (auto p = packets.pop(tok)) {
          owl::async::heartbeat();
          auto out = decode(p->get());
          if (!out) {
            failure.set(out.error());
            break;
          }
          if (!pass(*out)) break;
        }
        if (!tok.stop_requested()) {
          if (auto out = decode(nullptr); !out) {
            failure.set(out.error());
          } else if (pass(*out) && whole) {
            deinterlace(nullptr);
          }
        }
        frames.close();
      });

  auto scale_thread =
      owl::async::thread<std::jthread>::create("reduce-scale", [&] {
        const owl::async::Busy busy("scale the video", kStepLimit);
        std::optional<Scaler> scaler;
        SceneCut scenes;
        int src_w = 0;
        int src_h = 0;
        int src_format = -1;  // AVPixelFormat as AVFrame keeps it (an int).
        std::optional<double> t0;
        std::int64_t last_pts = -1;
        while (auto f = frames.pop(tok)) {
          owl::async::heartbeat();
          const AVFrame& frame = **f;
          // The scaler is made for one source size and format: a stream that
          // changes them mid-way (some do) needs a new one, or sws_scale reads
          // past the smaller frame.
          if (scaler && (frame.width != src_w || frame.height != src_h ||
                         frame.format != src_format)) {
            scaler.reset();
          }
          if (!scaler) {
            src_w = frame.width;
            src_h = frame.height;
            src_format = frame.format;
            auto s = Scaler::open(frame.width, frame.height,
                                  static_cast<AVPixelFormat>(frame.format),
                                  frame.color_range, frame.colorspace, plan.w,
                                  plan.h, kScaleThreads, full_range);
            if (!s) {
              failure.set(s.error());
              return;
            }
            scaler = std::move(*s);
          }
          const double t =
              frame.best_effort_timestamp != AV_NOPTS_VALUE
                  ? static_cast<double>(frame.best_effort_timestamp) *
                        av_q2d(frame.time_base)
                  : 0;
          if (!t0) {
            t0 = t;
            first_video_s = t;
          }
          // Timestamps relative to the first frame, kept strictly increasing.
          std::int64_t pts = std::llround((t - *t0) * 1e6);
          if (pts <= last_pts) pts = last_pts + 1;
          last_pts = pts;
          auto from = Clock::now();
          auto slot = enc->acquire(tok);
          timing.encoder += seconds_since(from);
          if (!slot) {
            failure.set(slot.error());
            return;
          }
          if (!*slot) return;  // stopped
          from = Clock::now();
          auto scaled =
              scaler->scale(frame, (*slot)->data, (*slot)->size, enc->layout());
          timing.scale += seconds_since(from);
          ++timing.frames;
          if (!scaled) {
            failure.set(scaled.error());
            return;
          }
          if (scenes.starts(frame, t)) {
            // An encoder that won't leaves the scene as it was before.
            if (enc->request_key()) ++timing.scenes;
          }
          if (auto r = enc->submit(**slot, pts); !r) {
            failure.set(r.error());
            return;
          }
        }
        if (!tok.stop_requested()) {
          if (auto r = enc->finish_input(tok); !r) failure.set(r.error());
        }
      });

  auto drain_thread =
      owl::async::thread<std::jthread>::create("reduce-drain", [&] {
        const owl::async::Busy busy("encode the video", kStepLimit);
        for (;;) {
          owl::async::heartbeat();
          auto pkt = enc->next(tok);
          if (!pkt) {
            failure.set(pkt.error());
            break;
          }
          if (!*pkt || !mux_queue.push(MuxItem{std::move(**pkt)}, tok)) break;
        }
        producer_done();
      });

  // Mux, on this thread.
  const auto started = Clock::now();
  double pos = 0, last_tick_wall = 0, last_tick_pos = 0;
  std::int64_t frames_since_tick = 0;
  bool have_video = false;
  std::vector<Packet> early_audio;  // audio before the first video packet,
                                    // waiting for its offset
  // The end of the audio written, on the output's timeline: a WebM gives only
  // the container's duration, which is the longest stream's.
  double audio_end = 0;
  const AVRational audio_tb = in->audio_time_base();
  auto note_audio = [&](const AVPacket& a) {
    if (a.pts != AV_NOPTS_VALUE) {
      audio_end = std::max(audio_end, static_cast<double>(a.pts + a.duration) *
                                              av_q2d(audio_tb) -
                                          first_video_s.load());
    }
  };
  while (auto item = mux_queue.pop(tok)) {
    owl::async::heartbeat();
    if (auto* v = std::get_if<EncodedPacket>(&*item)) {
      if (auto r = mux->write_video(*v, enc->extradata()); !r) {
        failure.set(r.error());
        break;
      }
      if (!have_video) {
        have_video = true;
        for (Packet& a : early_audio) {
          note_audio(*a);
          if (auto r = mux->write_audio(*a, first_video_s.load()); !r) {
            failure.set(r.error());
          }
        }
        early_audio.clear();
      }
      pos = static_cast<double>(v->pts_us) / 1e6 + 1 / plan.fps;
      ++frames_since_tick;
    } else {
      auto& a = std::get<Packet>(*item);
      if (!have_video) {
        early_audio.push_back(std::move(a));
      } else {
        note_audio(*a);
        if (auto r = mux->write_audio(*a, first_video_s.load()); !r) {
          failure.set(r.error());
          break;
        }
      }
    }
    if (const double wall = seconds_since(started);
        wall - last_tick_wall >= 1.0) {
      const double span = wall - last_tick_wall;
      if (progress) {
        progress(Progress{pos, info.dur, (pos - last_tick_pos) / span,
                          static_cast<double>(frames_since_tick) / span,
                          mux->bytes_written()});
      }
      last_tick_wall = wall;
      last_tick_pos = pos;
      frames_since_tick = 0;
    }
  }
  // A queue that drained (no stop) means the input read to its end: decide
  // here whether it ended early.
  std::optional<Error> early;
  if (!tok.stop_requested() && info.dur > 0 &&
      std::max(pos, audio_end) < info.dur - early_end_tolerance_s) {
    early = Error{Stage::input, "source ended early"};
  }
  stopper.request_stop();  // ends any thread still waiting
  input_thread.join();
  decode_thread.join();
  scale_thread.join();
  drain_thread.join();
  const auto finished = mux->finish();

  if (stop.stop_requested()) {  // the caller's stop wins over what it caused
                                // downstream
    return cancelled();
  }
  if (auto e = failure.get()) return std::unexpected(*e);
  if (!finished) return std::unexpected(finished.error());
  if (early) return std::unexpected(*early);
  const double wall = seconds_since(started);
  return Summary{job.out, pos, wall > 0 ? pos / wall : 0, timing};
}

}  // namespace vreduce

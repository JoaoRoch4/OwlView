// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_CORE_PROFILER_SAMPLER_H
#define OWL_CORE_PROFILER_SAMPLER_H

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

/**
 * @file
 * The app looking at its own threads (the user, 2026-12-27: "Coloca também um
 * profiler dentro dos apps de debug para o próprio app gerar uma call stack e
 * um frame graph"). Nothing of Android's is asked, so neither adb nor Shizuku
 * is needed: a signal stops a thread for some microseconds, and its handler
 * notes where the thread is, following the frame pointers the debuggable
 * builds keep (-fno-omit-frame-pointer). Linux only, which Android is.
 */
namespace owl::core::profiler {

/** Where one thread was at one moment. */
struct Sample {
  int thread = 0; /**< The system's id (gettid). */
  /** The function it was in first, its callers after: addresses. */
  std::vector<std::uintptr_t> frames;
  /**
   * The link register (arm64), 0 elsewhere: in a function that calls none,
   * the only trace of its caller.
   */
  std::uintptr_t link = 0;
  bool cut = false; /**< Deeper than kDepth: the first callers are missing. */
  /**
   * How many ticks it stands for: more than one where the kernel counts its
   * time in steps longer than the rate's.
   */
  int weight = 1;
};

/** What a recording, or one look, brought. */
struct Recording {
  std::vector<Sample> samples;
  std::map<int, std::string> threads; /**< The names, by id. */
  std::chrono::milliseconds length{0};
  std::size_t lost = 0; /**< Samples that found no room. */
};

/**
 * Samples every thread by the processor time it uses: a thread that sleeps is
 * never stopped and never counted, so the samples say where the processor
 * went. Threads born meanwhile come in at the next look().
 *
 * One at a time, on any thread but a signal's: start(), look() now and then,
 * stop().
 */
class Sampler {
 public:
  /** The most callers kept of one sample. */
  static constexpr std::size_t kDepth = 200;

  Sampler();
  ~Sampler();
  Sampler(const Sampler&) = delete;
  Sampler& operator=(const Sampler&) = delete;

  /** Samples each running thread rate times a second of its own time. */
  bool start(int rate);
  /** Takes the threads born since the last time. */
  void look();
  /** The end: what was sampled. */
  Recording stop();

  /**
   * Every thread's call stack now, a sample each, asleep or not. A sleeping
   * thread is woken by the signal and goes back to its wait. One that keeps
   * signals out, or doesn't answer in time, has no frames.
   */
  static Recording stacks();
  /** One thread's, the same way; no sample when it doesn't answer. */
  static Recording stackOf(int thread);

 private:
  class Room;
  class Timers;

  static Recording ask(const std::vector<int>& threads);

  std::unique_ptr<Room> room_;
  std::unique_ptr<Timers> timers_;
  std::map<int, std::string> names_;
  std::chrono::steady_clock::time_point began_;
};

}  // namespace owl::core::profiler

#endif  // OWL_CORE_PROFILER_SAMPLER_H

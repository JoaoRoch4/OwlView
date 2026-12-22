// SPDX-License-Identifier: BSD-3-Clause

#ifndef LATESTCALL_H
#define LATESTCALL_H

#include <owl/async/worker.h>

#include <functional>
#include <string_view>

#include "threadsafety.h"

namespace owl::android::notify {

/**
 * Runs the last call asked, on a thread of its own: Android's notification
 * calls. Each one is several round trips to Android's own process, and on the
 * GUI thread they held every touch: one took 1.8 s on the phone (simpleperf,
 * 2026-12-22). A call that hasn't begun when a newer one comes is dropped:
 * only what the notification says now matters, so each call says all of it.
 */
class LatestCall {
 public:
  /** name is the thread's, for the watchdog and the log. */
  explicit LatestCall(std::string_view name) : worker_(name) {}

  /** Never waits for the call. The last one still runs before this goes. */
  void post(std::function<void()> call);

 private:
  void runNext();

  owl::core::Mutex mutex_{"a notification's next call"};
  std::function<void()> next_ OWL_GUARDED_BY(mutex_);
  /** Last: destroyed first, once it has run what is queued. */
  owl::async::Worker worker_;
};

}  // namespace owl::android::notify

#endif  // LATESTCALL_H

// SPDX-License-Identifier: BSD-3-Clause

#include "latestcall.h"

#include <utility>

namespace owl::android::notify {

void LatestCall::post(std::function<void()> call) {
  {
    const owl::core::MutexLocker lock(&mutex_);
    const bool queued = static_cast<bool>(next_);
    next_ = std::move(call);
    if (queued) return;  // The task already queued runs this one instead.
  }
  static_cast<void>(worker_.post([this] { runNext(); }));
}

void LatestCall::runNext() {
  std::function<void()> call;
  {
    const owl::core::MutexLocker lock(&mutex_);
    call = std::exchange(next_, nullptr);
  }
  if (call) call();
}

}  // namespace owl::android::notify

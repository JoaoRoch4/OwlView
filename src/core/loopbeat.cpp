// SPDX-License-Identifier: BSD-3-Clause

#include "loopbeat.h"

#include <owl/async/registry.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "threadsafety.h"

namespace owl::core {

struct LoopBeat::State {
  State(std::string_view thread, std::chrono::milliseconds most)
      : name(thread), limit(most) {}

  const std::string name;
  const std::chrono::milliseconds limit;
  Mutex mutex{"a loop's beat"};
  /**
   * The thread in the registry, made and undone on that thread, as a Member
   * must be: from its first answer to the last.
   */
  std::optional<owl::async::Member> member OWL_GUARDED_BY(mutex);
  /** The last message sent; an older one's answer ends nothing. */
  std::uint64_t sent OWL_GUARDED_BY(mutex) = 0;
  /** It has no answer yet. */
  bool waiting OWL_GUARDED_BY(mutex) = false;
};

LoopBeat::LoopBeat(std::string_view name, Post post,
                   std::chrono::milliseconds limit,
                   std::chrono::milliseconds interval)
    : post_(post), state_(std::make_shared<State>(name, limit)) {
  timer_.setInterval(interval);
  timer_.callOnTimeout([this] { send(); });
}

LoopBeat::~LoopBeat() {
  setOn(false);
  post_([state = std::move(state_)] {
    const MutexLocker lock(state->mutex);
    state->member.reset();
  });
}

void LoopBeat::setOn(bool on) {
  if (on == timer_.isActive()) return;
  if (on) {
    timer_.start();
    send();
    return;
  }
  timer_.stop();
  const MutexLocker lock(state_->mutex);
  ++state_->sent;
  state_->waiting = false;
  if (state_->member) state_->member->end();
}

void LoopBeat::send() {
  std::uint64_t mine = 0;
  {
    const MutexLocker lock(state_->mutex);
    // The one before still waits: its time goes on counting.
    if (state_->waiting) return;
    state_->waiting = true;
    mine = ++state_->sent;
    if (state_->member) {
      state_->member->begin("the loop's turn", state_->limit);
    }
  }
  post_([state = state_, mine] {
    const MutexLocker lock(state->mutex);
    if (!state->member) {
      state->member.emplace(state->name, owl::async::Kind::kLoop);
    }
    if (mine != state->sent) return;
    state->waiting = false;
    state->member->end();
  });
}

}  // namespace owl::core

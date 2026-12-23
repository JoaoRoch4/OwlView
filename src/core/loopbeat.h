// SPDX-License-Identifier: BSD-3-Clause

#ifndef LOOPBEAT_H
#define LOOPBEAT_H

#include <QTimer>
#include <chrono>
#include <functional>
#include <memory>
#include <string_view>

namespace owl::core {

/**
 * Another thread's event loop in the watchdog's eyes (ThreadWatch), when the
 * loop isn't ours to look into, as Android's main thread's isn't: a message
 * goes to it once an interval, and until it is answered the thread counts as
 * at work. One stuck at something answers late, and past the limit the
 * watchdog says so. A stall longer than the interval and the limit together
 * is always seen, a shorter one by chance.
 *
 * Off, nothing is sent and nothing wakes. Lives on the GUI thread; the loop
 * may answer after it is gone.
 */
class LoopBeat {
 public:
  /** Runs a call on the loop's thread, later. */
  using Post = void (*)(std::function<void()> call);

  /** name is the thread's in the log and in the `threads` command. */
  LoopBeat(std::string_view name, Post post,
           std::chrono::milliseconds limit = std::chrono::seconds(1),
           std::chrono::milliseconds interval = std::chrono::seconds(1));
  /** The thread leaves the registry when it next answers. */
  ~LoopBeat();
  LoopBeat(const LoopBeat&) = delete;
  LoopBeat& operator=(const LoopBeat&) = delete;

  /** Off, a message still unanswered doesn't count any more. */
  void setOn(bool on);
  bool on() const { return timer_.isActive(); }

 private:
  struct State;

  void send();

  Post post_;
  std::shared_ptr<State> state_; /**< The messages' too. */
  QTimer timer_;
};

}  // namespace owl::core

#endif  // LOOPBEAT_H

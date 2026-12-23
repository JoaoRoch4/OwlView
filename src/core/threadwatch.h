// SPDX-License-Identifier: BSD-3-Clause

#ifndef THREADWATCH_H
#define THREADWATCH_H

#include <owl/async/watchdog.h>
#include <owl/external/qt/async/thread.h>

#include <QString>
#include <string_view>

namespace owl::core {

/**
 * The app's threads watched (the user, 2026-12-22: "um watchdog de thread
 * seria interessante, igual tinha no meu player antigo"): a warning in the
 * log when one stays at a piece of work past its limit, the GUI's past a
 * second, and when it goes on. main() has one, made right after the
 * application object, so it goes last: a thread still running then, which
 * nobody joined, is named too.
 */
class ThreadWatch {
 public:
  /** What the thread of that name is stuck at, or nothing. */
  using Where = QString (*)(std::string_view name);

  /** where answers on the watchdog's thread, once for each stall. */
  explicit ThreadWatch(Where where = nullptr);
  ~ThreadWatch();
  ThreadWatch(const ThreadWatch&) = delete;
  ThreadWatch& operator=(const ThreadWatch&) = delete;

  /** Every thread, a line each: its kind, what it is at and since when. */
  static QString list();

 private:
  void hear(const owl::async::Report& report);

  Where where_;
  owl::external::qt::async::LoopWatch gui_;
  owl::async::Watchdog dog_;
};

}  // namespace owl::core

#endif  // THREADWATCH_H

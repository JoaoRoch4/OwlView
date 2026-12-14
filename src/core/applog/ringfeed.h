// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_CORE_APPLOG_RINGFEED_H
#define OWL_CORE_APPLOG_RINGFEED_H

#include <owl/external/qt/log/ring.h>
#include <owl/hdelegate.h>

#include <QList>
#include <utility>

#include "threadsafety.h"

namespace owl::core::applog {

/**
 * Tells whoever reads the ring (the log windows' LogModel) that lines came
 * in. The ring has room for one notice; this hands it to each listener, on
 * the thread that logged (the log's own), under a lock that stop() also
 * takes: once stop() returns, the listener is told nothing more, so a model
 * can go while lines still come.
 */
class RingFeed {
 public:
  /** What a listener is told: it moves to its own thread itself. */
  using Notice = owl::HDelegate<void()>;

  /** Takes the ring's notice; the feed must outlive the lines it tells. */
  explicit RingFeed(owl::external::qt::log::Ring& ring) : ring_(ring) {
    ring_.set_notify(Notice::bind<&RingFeed::came>(*this));
  }
  ~RingFeed() { ring_.set_notify({}); }
  RingFeed(const RingFeed&) = delete;
  RingFeed& operator=(const RingFeed&) = delete;

  [[nodiscard]] owl::external::qt::log::Ring& ring() { return ring_; }

  /** notice is called after each line, until stop(key). */
  void listen(const void* key, Notice notice) {
    const MutexLocker lock(&mutex_);
    listeners_.append({key, notice});
  }

  /** No notice for key from now on. */
  void stop(const void* key) {
    const MutexLocker lock(&mutex_);
    listeners_.removeIf(
        [key](const auto& entry) { return entry.first == key; });
  }

 private:
  void came() {
    const MutexLocker lock(&mutex_);
    for (const auto& [key, notice] : listeners_) notice();
  }

  owl::external::qt::log::Ring& ring_;
  Mutex mutex_;
  QList<std::pair<const void*, Notice>> listeners_ OWL_GUARDED_BY(mutex_);
};

}  // namespace owl::core::applog

#endif  // OWL_CORE_APPLOG_RINGFEED_H

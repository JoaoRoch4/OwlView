// SPDX-License-Identifier: BSD-3-Clause

#ifndef KNOWNPOSTS_H
#define KNOWNPOSTS_H

#include <owl/async/worker.h>

#include <QSet>
#include <QString>
#include <QUrl>
#include <chrono>
#include <optional>

#include "downloadmanager.h"
#include "threadsafety.h"

namespace owl::connection::bridge {

/**
 * What the server's POST /v1/known answers for a post (the script's
 * contract, AppPostKnown): "saved", "queued", "failed" or "none". The posts
 * MediaDb keeps are copied in memory by a read on its own thread (the GUI
 * thread never asks the database), at once and again whenever the copy is
 * older than fresh when asked; an answer always comes from the copy at
 * hand. A download of this run counts through its status.
 */
class KnownPosts {
 public:
  /** How long a copy of the kept posts serves before it is read again. */
  static constexpr std::chrono::milliseconds kFresh{10000};

  explicit KnownPosts(std::chrono::milliseconds fresh = kFresh);
  ~KnownPosts();
  KnownPosts(const KnownPosts&) = delete;
  KnownPosts& operator=(const KnownPosts&) = delete;

  /**
   * The answer for the post whose page is page, its newest download's
   * status given (DownloadManager::postStatus()); asks for a new copy when
   * this one is stale.
   */
  QString of(const QUrl& page,
             std::optional<owl::jobs::DownloadManager::Status> status);
  /** Waits for a read in progress (the tests). */
  void flush();

  /**
   * The answer from whether the database keeps the post and its newest
   * download's status: in flight (waiting, running or paused) is queued,
   * whatever is kept; then kept or done is saved; then failed; else none.
   */
  static QString answer(
      bool kept, std::optional<owl::jobs::DownloadManager::Status> status);

 private:
  /** Asks for a read of the kept posts unless one is on its way. */
  void read();

  const std::chrono::milliseconds fresh_;
  mutable owl::core::Mutex mutex_;
  QSet<QString> kept_ OWL_GUARDED_BY(mutex_);
  /** When the copy was read; none before the first read ends. */
  std::optional<std::chrono::steady_clock::time_point> read_at_
      OWL_GUARDED_BY(mutex_);
  bool reading_ OWL_GUARDED_BY(mutex_) = false;
  owl::async::Worker worker_; /**< Last: its reads end before the rest goes. */
};

}  // namespace owl::connection::bridge

#endif  // KNOWNPOSTS_H

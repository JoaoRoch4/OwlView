// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_CONNECTION_BRIDGE_LOGSTREAM_H
#define OWL_CONNECTION_BRIDGE_LOGSTREAM_H

#include <QIODevice>
#include <QObject>
#include <QTimer>
#include <QtTypes>
#include <atomic>

#include "ringfeed.h"

namespace owl::connection::bridge {

/**
 * The app's log on a connection as it comes, GET /debug/stream (the user,
 * 2026-12-22: "cria um streaming de log pela ponte de debug"): a line of
 * text per line, as the run's file has them (logfile::format), the ones the
 * ring keeps first. It lives until the connection goes, which is its parent.
 *
 * Lines gather before each write, as in the log window. A reader that stops
 * reading holds the next ones back, in the ring and not in the socket; past
 * what the ring keeps they are gone, and a line says how many.
 */
class LogStream : public QObject {
  Q_OBJECT

 public:
  /** How long lines gather before they are written. */
  static constexpr int kGatherMs = 100;
  /** Bytes a reader may leave unread before the next lines wait. */
  static constexpr qint64 kBacklog = qint64{256} * 1024;

  /**
   * Streams feed's lines to out: those after since, then each new one. A
   * since past the last line (one of another run) starts with the next.
   */
  LogStream(QIODevice* out, qint64 since, owl::core::applog::RingFeed& feed);
  ~LogStream() override;
  LogStream(const LogStream&) = delete;
  LogStream& operator=(const LogStream&) = delete;

 private:
  /** On the log's thread: one queued read per batch. */
  void linesCame();
  void pull();

  QIODevice* out_;
  owl::core::applog::RingFeed& feed_;
  qint64 seen_;       /**< The last line written. */
  bool held_ = false; /**< Lines wait for the reader. */
  std::atomic<bool> pending_{false};
  QTimer timer_;
};

}  // namespace owl::connection::bridge

#endif  // OWL_CONNECTION_BRIDGE_LOGSTREAM_H

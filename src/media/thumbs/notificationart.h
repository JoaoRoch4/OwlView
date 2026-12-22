// SPDX-License-Identifier: BSD-3-Clause

#ifndef NOTIFICATIONART_H
#define NOTIFICATIONART_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUrl>
#include <functional>

#include "threadsafety.h"

namespace owl::media::thumbs {

/**
 * The media notification's picture, made off the GUI thread. Until
 * 0.1.87-beta it was made on it, at each change of video, and held every
 * touch meanwhile: up to 6.2 s on the phone, in a debug build (simpleperf,
 * 2026-12-22). Two threads (the user, 2026-12-22: "seria bom 2 threads pra
 * descomprimir"): each picture is decoded on one, so a video skipped at once
 * doesn't hold back the next one's. Only the last one asked is made and kept.
 */
class NotificationArt : public QObject {
  Q_OBJECT

 public:
  /** key's picture as PNG bytes, empty when there is none yet. Called on this
   * object's threads. */
  using Make = std::function<QByteArray(const QString& key)>;

  explicit NotificationArt(Make make, QObject* parent = nullptr);
  /** Waits for the pictures being made. */
  ~NotificationArt() override;

  /**
   * source's picture if it is the one kept. Else empty, at once, and made()
   * tells when it is; never, when there is none yet.
   */
  QByteArray bytes(const QUrl& source, const QString& key);
  /** key's picture is another one from now on: made again when asked. */
  void forget(const QString& key);
  /** The same for any key. */
  void clear();

 signals:
  /** bytes() has source's picture now. Said on one of this object's threads. */
  void made(const QUrl& source);

 private:
  void make(const QUrl& source, const QString& key, quint64 ticket);

  const Make make_;
  owl::core::Mutex mutex_{"the notification's picture"};
  QString key_ OWL_GUARDED_BY(mutex_); /**< Whose art_ is; empty: none's. */
  QByteArray art_ OWL_GUARDED_BY(mutex_);
  QString making_ OWL_GUARDED_BY(mutex_); /**< Being made; empty: none. */
  /** The last one asked's: a task with another is no longer wanted. */
  quint64 ticket_ OWL_GUARDED_BY(mutex_) = 0;
  QThreadPool pool_;
};

}  // namespace owl::media::thumbs

#endif  // NOTIFICATIONART_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef STREAMBUFFER_H
#define STREAMBUFFER_H

#include <owl/async/errand.h>
#include <qqmlregistration.h>

#include <QElapsedTimer>
#include <QMediaPlayer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <memory>

#include "buffergate.h"
#include "streamfetch.h"

namespace owl::media::playback {

/**
 * A video from the web on the player, through a file it is brought whole to
 * (StreamFetch), and its play held while too little of it came (BufferGate):
 * the player is paused, waiting() says it is only that, and it goes on by
 * itself. PlayerSession owns it and gives it the links it can take; whatever
 * else goes on the player goes after letGo().
 */
class StreamBuffer : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("PlayerSession's.")
  /** The play waits for the video to come: it goes on by itself. */
  Q_PROPERTY(bool waiting READ waiting NOTIFY changed FINAL)
  /** How far the video came from where it plays, 0 to 1; 0 for a file. */
  Q_PROPERTY(double reach READ reach NOTIFY changed FINAL)
  /** What the user reads while it waits; empty otherwise. */
  Q_PROPERTY(QString status READ status NOTIFY changed FINAL)

 public:
  explicit StreamBuffer(QObject* parent = nullptr);
  ~StreamBuffer() override;

  /** Whether url may be brought ahead: a video's own link on the web. */
  [[nodiscard]] static bool takes(const QUrl& url);

  /**
   * url on player, read through the file; what was there goes. audio: its
   * sound, when that is another file (StreamPair).
   */
  void open(QMediaPlayer* player, const QUrl& url, const QUrl& audio = QUrl());
  /**
   * source on player as it is (a file; none), and the video from the web let
   * go of. keep: its file stays, for an open() of the same link.
   */
  void set(QMediaPlayer* player, const QUrl& source, bool keep = false);
  /** The link on the player is read through the file. */
  [[nodiscard]] bool on() const { return device_ != nullptr; }
  /** It couldn't be brought ahead: the player is to have the link itself. */
  [[nodiscard]] bool refused() const;

  /**
   * What brings the picture on the player; null for a file, or refused.
   */
  [[nodiscard]] std::shared_ptr<owl::connection::web::StreamFetch> fetch()
      const;

  [[nodiscard]] bool waiting() const { return waiting_; }
  [[nodiscard]] double reach() const { return reach_; }
  [[nodiscard]] QString status() const { return status_; }

  /** The user paused it while it waited: it stays paused. */
  Q_INVOKABLE void stopWaiting();

 signals:
  void changed();

 private:
  /** The player starts to play, or 250 ms went by: play, wait or go on. */
  void look();
  void show(bool waiting, double reach, const QString& status);
  /** The reads end, so the player can be given something else. */
  void hangUp();
  /** The file and its thread go, off this thread: it waits for them. */
  void drop();

  QPointer<QMediaPlayer> player_;
  QMetaObject::Connection state_connection_;
  std::shared_ptr<owl::connection::web::StreamSource> fetch_;
  QUrl audio_; /**< fetch_'s sound, when apart. */
  std::unique_ptr<owl::connection::web::StreamDevice> device_;
  BufferGate gate_;
  QTimer timer_;
  QElapsedTimer waited_;
  bool started_ = false; /**< It played already: a wait is a stall. */
  bool waiting_ = false;
  double reach_ = 0;
  QString status_;
  owl::async::Errand ending_{"stream end"}; /**< Last: it ends the fetches. */
};

}  // namespace owl::media::playback

#endif  // STREAMBUFFER_H

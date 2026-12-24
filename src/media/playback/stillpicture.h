// SPDX-License-Identifier: BSD-3-Clause

#ifndef STILLPICTURE_H
#define STILLPICTURE_H

#include <owl/async/errand.h>

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <atomic>
#include <memory>

#include "streamfetch.h"

namespace owl::media::playback {

/**
 * Whether what plays is a picture that stands still, a song in a video's
 * clothes: it is heard, not watched, so a drawer or the home screen doesn't
 * pause it, the screen may go dark and no small window follows the user
 * (2026-12-24: "quando estiver ouvindo uma música, faz o player não parar
 * quando você acessa uma gaveta, e também faz o player detectar quando o vídeo
 * tem um frame só"). The file's packets are read on a thread of its own
 * (SoftFrames::isStill), moments after it starts to play.
 */
class StillPicture : public QObject {
  Q_OBJECT

 public:
  /** After the player opened a file, and after a link began to come. */
  static constexpr int kFileWaitMs = 300;
  static constexpr int kWebWaitMs = 4000;

  explicit StillPicture(QObject* parent = nullptr);
  ~StillPicture() override;

  /**
   * media goes on the player: a file, or what fetch brings (its picture,
   * when apart). What was known of the last one goes.
   */
  void look(const QUrl& media,
            std::shared_ptr<owl::connection::web::StreamFetch> fetch);
  /** Nothing is on the player. */
  void forget();
  [[nodiscard]] bool still() const { return still_; }
  /** Tests: other waits. */
  void setWait(int ms) { wait_ms_ = ms; }

 signals:
  void changed();

 private:
  /** One reading; any thread may end it. */
  struct Reading {
    QUrl media;
    std::shared_ptr<owl::connection::web::StreamSide> side;
    std::atomic<bool> gone = false;
  };

  void begin();
  void stop();
  void set(bool still);

  QUrl media_;
  std::shared_ptr<owl::connection::web::StreamFetch> fetch_;
  std::shared_ptr<Reading> reading_;
  QTimer timer_;
  int wait_ms_ = -1;
  int tries_ = 0;
  bool still_ = false;
  owl::async::Errand errand_{"still picture"}; /**< Last: destroyed first. */
};

}  // namespace owl::media::playback

#endif  // STILLPICTURE_H

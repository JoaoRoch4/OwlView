// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIANOTIFICATION_H
#define MEDIANOTIFICATION_H

#include <QByteArray>
#include <QObject>
#include <QString>

#include "latestcall.h"

namespace owl::android::notify {

/**
 * Playback in the background with its controls (the user's request,
 * 2026-10-25: music was cut once the app left the screen): on Android a
 * foreground service of type mediaPlayback with a MediaSession and its
 * notification (android/src/…/PlaybackService.kt), which keep the app
 * running and give the notification, the lock screen and a headset previous,
 * play/pause, next and a seek bar. PlayerSession tells it what plays (show)
 * and when nothing is loaded (hide); the controls come back as signals, on
 * the GUI thread. The first play of a run asks for the notifications'
 * permission. Elsewhere it does nothing.
 */
class MediaNotification : public QObject {
  Q_OBJECT

 public:
  explicit MediaNotification(QObject* parent = nullptr);
  ~MediaNotification() override;

  /**
   * What plays, and where: shows the notification, or updates it. art is a
   * picture's bytes (the video's thumbnail as PNG, made in memory), or
   * empty for none.
   */
  void show(const QString& title, const QString& artist, const QByteArray& art,
            bool playing, qint64 position_ms, qint64 duration_ms, double speed);
  /** Nothing loaded: the notification and the service go. */
  void hide();
  bool shown() const { return shown_; }

 signals:
  void playRequested();
  void pauseRequested();
  void nextRequested();
  void previousRequested();
  /** The session's stop, or the app swiped from the recent apps. */
  void stopRequested();
  void seekRequested(qint64 position_ms);

 private:
  /**
   * The first play of a run: notifications allowed, and once ever the app
   * out of battery optimization.
   */
  void askOnce();

  bool shown_ = false;
  bool asked_ = false;
  /** Android's calls, off the GUI thread. Last: it runs hide()'s at the end. */
  LatestCall calls_{"player notification"};
};

}  // namespace owl::android::notify

#endif  // MEDIANOTIFICATION_H

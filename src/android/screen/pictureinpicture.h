// SPDX-License-Identifier: BSD-3-Clause

#ifndef PICTUREINPICTURE_H
#define PICTUREINPICTURE_H

#include <qqmlregistration.h>

#include <QObject>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QTimer>

namespace owl::android::screen {

/**
 * The video in a small window over the other apps (the user, 2026-12-24:
 * "Faz o pip do owlview"): Android's picture-in-picture
 * (PictureInPicture.kt). It comes by itself when the user leaves the app with
 * a video playing (Preferences::autoPictureInPicture), or by enter(), the
 * player's button. The buttons on it are the ones of the app's media session
 * (PlaybackService.kt). QML says what plays and where; while active(), it
 * shows the video alone. Elsewhere than Android there is none.
 */
class PictureInPicture : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  /** This phone has it. */
  Q_PROPERTY(bool available READ available CONSTANT FINAL)
  /** The app is in the small window now. */
  Q_PROPERTY(bool active READ active NOTIFY activeChanged FINAL)
  /** A video plays on the player, on show: what leaving the app takes along. */
  Q_PROPERTY(bool ready READ ready WRITE setReady NOTIFY readyChanged FINAL)
  /** The video's width over its height, as it shows; 0 while unknown. */
  Q_PROPERTY(
      double aspect READ aspect WRITE setAspect NOTIFY aspectChanged FINAL)
  /**
   * Where the video is in the app's window: Android shrinks that part of it,
   * not the whole screen.
   */
  Q_PROPERTY(QRectF frame READ frame WRITE setFrame NOTIFY frameChanged FINAL)

 public:
  /** What Android is told: as it is to be when the user leaves, or now. */
  struct Request {
    bool automatic = false; /**< Leaving the app enters it. */
    bool enter = false;     /**< Now. */
    QSize shape;            /**< Its shape, within what Android takes. */
    QRect frame;            /**< In the screen's pixels; empty: unknown. */
    bool operator==(const Request&) const = default;
  };
  using Teller = void (*)(const Request& request);

  explicit PictureInPicture(QObject* parent = nullptr);
  /** teller stands in for Android (the tests). */
  PictureInPicture(bool available, Teller teller, QObject* parent = nullptr);
  ~PictureInPicture() override;

  bool available() const { return available_; }
  bool active() const { return active_; }
  bool ready() const { return ready_; }
  void setReady(bool ready);
  double aspect() const { return aspect_; }
  void setAspect(double aspect);
  QRectF frame() const { return frame_; }
  void setFrame(const QRectF& frame);

  /** The small window now, with what is on the player. */
  Q_INVOKABLE void enter();

  /** Android's word: in it or out; closed: by its X, not back to the app. */
  void changed(bool active, bool closed);

  /**
   * aspect as Android takes it: from 1:2.39 to 2.39:1, past that it refuses
   * (a tall story or a cinema strip gets bars). 16:9 while unknown.
   */
  static QSize shapeOf(double aspect);

 signals:
  void activeChanged();
  void readyChanged();
  void aspectChanged();
  void frameChanged();
  /** The small window's X: the video stops. */
  void closed();

 private:
  Request request() const;
  void tell();

  const bool available_;
  const Teller teller_;
  bool active_ = false;
  bool ready_ = false;
  double aspect_ = 0;
  QRectF frame_;
  Request told_;
  QTimer timer_; /**< A layout moves the frame many times: told once. */
};

}  // namespace owl::android::screen

#endif  // PICTUREINPICTURE_H

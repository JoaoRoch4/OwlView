// SPDX-License-Identifier: BSD-3-Clause

#ifndef VIDEOASPECT_H
#define VIDEOASPECT_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QRectF>
#include <QSizeF>
#include <QString>

#include "preferences.h"

namespace owl::media::playback {

struct AspectChoice;

/**
 * How the video fills its frame (VideoStage), as chosen in the paused
 * video's menu (AspectMenu.qml; the user's request of 2026-11-28): Automatic
 * is the rule of Settings → Playback (in full screen, a video of nearly the
 * screen's shape fills it, framepacing::cropsToFill); Fit shows it whole,
 * Fill always fills, and 21:9, 16:9 and 4:3 zoom it into the widest box of
 * that shape the frame holds, in its middle, cropping what goes past it.
 * Never stretched (the user, 2026-11-28: "não estica! amplia"): the video
 * keeps its own shape in every mode. A picture on show stays whole. The stage
 * sets what it shows (the frame, the video's shape, full screen, a picture);
 * QML reads box and crops. The choice stays for the run (not saved):
 * a series in 21:9 keeps it from one episode to the next, Automatic undoes it.
 */
class VideoAspect : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(Mode mode READ mode WRITE setMode NOTIFY modeChanged FINAL)
  /**
   * What the stage shows: its size, the video's width / height (0 unknown),
   * full screen, Settings → Playback's rule, a picture in place of a video.
   */
  Q_PROPERTY(QSizeF frame READ frame WRITE setFrame NOTIFY changed FINAL)
  Q_PROPERTY(double videoAspect READ videoAspect WRITE setVideoAspect NOTIFY
                 changed FINAL)
  Q_PROPERTY(
      bool fullScreen READ fullScreen WRITE setFullScreen NOTIFY changed FINAL)
  Q_PROPERTY(owl::core::Preferences::FullScreenFill fullScreenFill READ
                 fullScreenFill WRITE setFullScreenFill NOTIFY changed FINAL)
  Q_PROPERTY(bool picture READ picture WRITE setPicture NOTIFY changed FINAL)
  /**
   * Where the video goes in the frame, and how it fills that box: zoomed
   * to cover it (cropped), or else whole (VideoOutput's fill modes).
   */
  Q_PROPERTY(QRectF box READ box NOTIFY changed FINAL)
  Q_PROPERTY(bool crops READ crops NOTIFY changed FINAL)

 public:
  /**
   * The menu's order. Not kAuto: QML only reaches enum values that start
   * with a capital.
   */
  enum Mode { Auto, Fit, Fill, Ratio21x9, Ratio16x9, Ratio4x3 };
  Q_ENUM(Mode)

  explicit VideoAspect(QObject* parent = nullptr);

  Mode mode() const { return mode_; }
  void setMode(Mode mode);
  QSizeF frame() const { return frame_; }
  void setFrame(QSizeF frame);
  double videoAspect() const { return video_aspect_; }
  void setVideoAspect(double aspect);
  bool fullScreen() const { return full_screen_; }
  void setFullScreen(bool full_screen);
  owl::core::Preferences::FullScreenFill fullScreenFill() const {
    return fill_;
  }
  void setFullScreenFill(owl::core::Preferences::FullScreenFill fill);
  bool picture() const { return picture_; }
  void setPicture(bool picture);

  QRectF box() const;
  bool crops() const;

  /** The menu's rows: every mode in order, with its name. */
  Q_INVOKABLE QList<owl::media::playback::AspectChoice> choices() const;
  /**
   * The width / height of the box a mode zooms the video into; 0 for the
   * others.
   */
  static double ratioOf(Mode mode);

 signals:
  void modeChanged();
  /** box or crops may be different. */
  void changed();

 private:
  Mode mode_ = Auto;
  QSizeF frame_;
  double video_aspect_ = 0;
  bool full_screen_ = false;
  owl::core::Preferences::FullScreenFill fill_ =
      owl::core::Preferences::NearShape;
  bool picture_ = false;
};

/** One row of the aspect menu: the mode, and its name. */
struct AspectChoice {
  Q_GADGET
  QML_VALUE_TYPE(aspectChoice)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(owl::media::playback::VideoAspect::Mode mode MEMBER mode FINAL)
  Q_PROPERTY(QString text MEMBER text FINAL)

 public:
  VideoAspect::Mode mode = VideoAspect::Auto;
  QString text;

  friend bool operator==(const AspectChoice&, const AspectChoice&) = default;
};

}  // namespace owl::media::playback

#endif  // VIDEOASPECT_H

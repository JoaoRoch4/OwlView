// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCREENRATE_H
#define SCREENRATE_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>

namespace owl::media::playback {

/**
 * The screen's refresh rate (the user's rules of 2026-11-16): the
 * interface at the phone's own, and a video alone on screen, or a
 * thumbnail's preview, in step with the video (framepacing::screenRateFor).
 * Main.qml tells it what plays and whether the interface is over it; it asks
 * Android for the window's display mode (RefreshRate.kt, setRefreshRate)
 * among the display's own rates (RefreshRate.kt, refreshRates), read once.
 * Off Android it only decides.
 */
class ScreenRate : public QObject {
  Q_OBJECT
  QML_ELEMENT
  /** The frame rate of the video playing; 0 while none plays. */
  Q_PROPERTY(double videoFps READ videoFps WRITE setVideoFps NOTIFY
                 videoFpsChanged FINAL)
  /**
   * Nothing of the interface over the video: full screen, the controls
   * hidden, no drawer, menu or home screen.
   */
  Q_PROPERTY(bool videoAlone READ videoAlone WRITE setVideoAlone NOTIFY
                 videoAloneChanged FINAL)
  /** The frame rate of a thumbnail's preview playing; 0 while none does. */
  Q_PROPERTY(double previewFps READ previewFps WRITE setPreviewFps NOTIFY
                 previewFpsChanged FINAL)
  /** What the screen is asked for now; 0 for the phone's own. */
  Q_PROPERTY(double rate READ rate NOTIFY rateChanged FINAL)

 public:
  explicit ScreenRate(QObject* parent = nullptr);

  double videoFps() const { return video_fps_; }
  void setVideoFps(double fps);
  bool videoAlone() const { return video_alone_; }
  void setVideoAlone(bool alone);
  double previewFps() const { return preview_fps_; }
  void setPreviewFps(double fps);
  double rate() const { return rate_; }

 signals:
  void videoFpsChanged();
  void videoAloneChanged();
  void previewFpsChanged();
  void rateChanged();

 private:
  void update();

  QList<double> rates_; /**< The display's modes' refresh rates. */
  double video_fps_ = 0;
  bool video_alone_ = false;
  double preview_fps_ = 0;
  double rate_ = 0;
};

}  // namespace owl::media::playback

#endif  // SCREENRATE_H

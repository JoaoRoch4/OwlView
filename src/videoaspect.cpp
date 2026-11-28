// SPDX-License-Identifier: BSD-3-Clause

#include "videoaspect.h"

#include <algorithm>

#include "framepacing.h"

namespace {

bool known(VideoAspect::Mode mode) {
  return mode >= VideoAspect::Auto && mode <= VideoAspect::Ratio4x3;
}

AspectChoice choice(VideoAspect::Mode mode, const QString& text) {
  AspectChoice result;
  result.mode = mode;
  result.text = text;
  return result;
}

}  // namespace

VideoAspect::VideoAspect(QObject* parent) : QObject(parent) {}

void VideoAspect::setMode(Mode mode) {
  if (!known(mode) || mode == mode_) return;
  mode_ = mode;
  emit modeChanged();
  emit changed();
}

void VideoAspect::setFrame(QSizeF frame) {
  if (frame == frame_) return;
  frame_ = frame;
  emit changed();
}

void VideoAspect::setVideoAspect(double aspect) {
  if (aspect == video_aspect_) return;
  video_aspect_ = aspect;
  emit changed();
}

void VideoAspect::setFullScreen(bool full_screen) {
  if (full_screen == full_screen_) return;
  full_screen_ = full_screen;
  emit changed();
}

void VideoAspect::setFullScreenFill(Preferences::FullScreenFill fill) {
  if (fill == fill_) return;
  fill_ = fill;
  emit changed();
}

void VideoAspect::setPicture(bool picture) {
  if (picture == picture_) return;
  picture_ = picture;
  emit changed();
}

double VideoAspect::ratioOf(Mode mode) {
  switch (mode) {
    case Ratio21x9:
      return 21.0 / 9.0;
    case Ratio16x9:
      return 16.0 / 9.0;
    case Ratio4x3:
      return 4.0 / 3.0;
    case Auto:
    case Fit:
    case Fill:
    case Stretch:
      break;
  }
  return 0;
}

QRectF VideoAspect::box() const {
  if (frame_.isEmpty()) return {};
  const QRectF whole(QPointF(0, 0), frame_);
  const double ratio = ratioOf(mode_);
  if (picture_ || ratio <= 0) return whole;
  // The widest box of that shape the frame holds, in its middle.
  const double width = std::min(frame_.width(), frame_.height() * ratio);
  const double height = width / ratio;
  return {(frame_.width() - width) / 2, (frame_.height() - height) / 2, width,
          height};
}

bool VideoAspect::crops() const {
  if (picture_ || frame_.isEmpty() || !(video_aspect_ > 0)) return false;
  const double frame_aspect = frame_.width() / frame_.height();
  switch (mode_) {
    case Auto:
      // Preferences::FullScreenFill and framepacing::FillMode, the same
      // order (PlayerSession::cropsToFill).
      return full_screen_ && framepacing::cropsToFill(
                                 video_aspect_, frame_aspect,
                                 static_cast<framepacing::FillMode>(fill_));
    case Fill:
      return true;
    case Fit:
    case Stretch:
    case Ratio21x9:
    case Ratio16x9:
    case Ratio4x3:
      break;
  }
  return false;
}

bool VideoAspect::stretches() const {
  return !picture_ && (mode_ == Stretch || ratioOf(mode_) > 0);
}

QList<AspectChoice> VideoAspect::choices() const {
  return {choice(Auto, tr("Automatic")), choice(Fit, tr("Fit")),
          choice(Fill, tr("Fill")),      choice(Stretch, tr("Stretch")),
          choice(Ratio21x9, tr("21:9")), choice(Ratio16x9, tr("16:9")),
          choice(Ratio4x3, tr("4:3"))};
}

#include "moc_videoaspect.cpp"  // IWYU pragma: keep

// SPDX-License-Identifier: BSD-3-Clause

#include "mediaplayer.h"

#include <QQuickWindow>
#include <QSGImageNode>
#include <algorithm>
#include <utility>

#include "pictures.h"

QQuickVideoOutput::QQuickVideoOutput(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
  connect(this, &QQuickVideoOutput::fillModeChanged, this,
          [this] { update(); });
}

QRectF QQuickVideoOutput::contentRect() const {
  if (picture_.isNull() || fill_mode_ == Stretch) return boundingRect();
  const QSizeF size =
      QSizeF(picture_.size())
          .scaled(boundingRect().size(), fill_mode_ == PreserveAspectCrop
                                             ? Qt::KeepAspectRatioByExpanding
                                             : Qt::KeepAspectRatio);
  QRectF rect(QPointF(), size);
  rect.moveCenter(boundingRect().center());
  return rect;
}

// By the GPU, as the app's frames: Qt's software painter crashed now and then
// drawing the picture scaled (2026-12-24).
QSGNode* QQuickVideoOutput::updatePaintNode(QSGNode* node,
                                            UpdatePaintNodeData* data) {
  Q_UNUSED(data)
  const QRectF whole = contentRect();
  const QRectF seen = whole.intersected(boundingRect());
  if (picture_.isNull() || seen.isEmpty()) {
    delete node;
    return nullptr;
  }
  auto* image = static_cast<QSGImageNode*>(node);
  if (!image) {
    image = window()->createImageNode();
    image->setOwnsTexture(true);
    image->setFiltering(QSGTexture::Linear);
    new_picture_ = true;
  }
  if (std::exchange(new_picture_, false)) {
    image->setTexture(window()->createTextureFromImage(
        picture_, QQuickWindow::TextureIsOpaque));
  }
  // Cropped, only the part on show: nothing is drawn outside the item.
  const qreal scale = picture_.width() / whole.width();
  image->setRect(seen);
  image->setSourceRect((seen.x() - whole.x()) * scale,
                       (seen.y() - whole.y()) * scale, seen.width() * scale,
                       seen.height() * scale);
  return image;
}

void QQuickVideoOutput::geometryChange(const QRectF& next,
                                       const QRectF& before) {
  QQuickItem::geometryChange(next, before);
  update();
}

void QQuickVideoOutput::show(const QImage& picture) {
  picture_ = picture;
  new_picture_ = true;
  emit sourceRectChanged();
  update();
}

QMediaPlayer::QMediaPlayer(QObject* parent)
    : ObjectDouble(parent, owl::shell::Quiet{}) {
  timer_.setInterval(100);
  connect(&timer_, &QTimer::timeout, this, &QMediaPlayer::tick);
  connect(this, &QMediaPlayer::videoOutputChanged, this, &QMediaPlayer::draw);
  owl::shell::enroll(this, *this, "QMediaPlayer");
}

void QMediaPlayer::setSource(const QUrl& source) {
  if (source_ == source) return;
  source_ = source;
  position_ = 0;
  if (source_.isEmpty()) stop();
  emit sourceChanged();
  emit positionChanged();
  emit mediaStatusChanged();
  picture_ = source.toString(QUrl::FullyEncoded);
  // TypeScript's answer sets the duration and the picture's shape.
  wrote("source", owl::shell::toJson(source));
  draw();
}

void QMediaPlayer::setVideoOutput(QObject* output) {
  if (video_output_ == output) return;
  video_output_ = output;
  emit videoOutputChanged();
}

void QMediaPlayer::setAudioOutput(QObject* output) {
  if (audio_output_ == output) return;
  audio_output_ = output;
  emit audioOutputChanged();
}

void QMediaPlayer::setDuration(qint64 duration) {
  if (duration_ == duration) return;
  duration_ = duration;
  emit durationChanged();
}

void QMediaPlayer::setPosition(qint64 position) {
  position = std::clamp<qint64>(position, 0, std::max<qint64>(duration_, 0));
  if (position_ == position) return;
  position_ = position;
  emit positionChanged();
}

void QMediaPlayer::stop() {
  turn(StoppedState);
  setPosition(0);
}

bool QMediaPlayer::take(const QString& name, const QJsonValue& value) {
  if (name == QLatin1StringView("source")) {
    setSource(QUrl(value.toString()));
  } else if (name == QLatin1StringView("duration")) {
    setDuration(value.toInteger());
  } else if (name == QLatin1StringView("picture")) {
    picture_ = value.toString();
    draw();
  } else if (name == QLatin1StringView("position")) {
    setPosition(value.toInteger());
  } else if (name == QLatin1StringView("playing")) {
    turn(value.toBool() ? PlayingState : PausedState);
  } else {
    return Double::take(name, value);
  }
  return true;
}

void QMediaPlayer::turn(PlaybackState state) {
  if (state == PlayingState && !hasMedia()) return;
  if (state_ == state) return;
  state_ = state;
  if (state == PlayingState) {
    clock_.start();
    timer_.start();
  } else {
    timer_.stop();
  }
  emit playbackStateChanged();
}

void QMediaPlayer::tick() {
  const qint64 next =
      position_ +
      static_cast<qint64>(static_cast<qreal>(clock_.restart()) * rate_);
  if (duration_ > 0 && next >= duration_) {
    setPosition(loops_ == Infinite ? 0 : duration_);
    if (loops_ != Infinite) turn(PausedState);
    return;
  }
  setPosition(next);
}

void QMediaPlayer::draw() {
  if (auto* const output =
          qobject_cast<QQuickVideoOutput*>(video_output_.data())) {
    output->show(hasMedia() ? owl::shell::picture(picture_, QSize(720, 720))
                            : QImage());
  }
}

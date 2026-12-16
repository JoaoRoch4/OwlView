// SPDX-License-Identifier: BSD-3-Clause

#include "animatedpicture.h"

#include <QFile>
#include <QPointer>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTexture>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <deque>
#include <span>
#include <utility>

#include "applogcalls.h"
#include "mediakind.h"
#include "owl/external/qt/async/async.h"
#include "owl/image/animation.h"
#include "owl/image/scale.h"

namespace owl::media::images {

namespace {

using std::chrono::milliseconds;

// How often a picture looks whether it is inside its window: a list moving
// under it doesn't tell it (the OnScreenImage's way).
constexpr milliseconds kLookEvery{300};
// A frame shorter than this plays at kShortFrame, as browsers do: many GIFs
// say 0 or 10 ms and mean "fast", not "as fast as the screen".
constexpr milliseconds kShortest{20};
constexpr milliseconds kShortFrame{100};

// The places to play, shared by every picture (all on the GUI thread).
struct Places {
  int playing = 0;
  std::deque<QPointer<AnimatedPicture>> waiting;
};

Places& places() {
  static Places shared;
  return shared;
}

// The frame's pixels as a QImage that owns them.
QImage imageOf(owl::image::Pixels pixels) {
  const auto size = pixels.size;
  const auto stride = static_cast<qsizetype>(pixels.stride);
  std::byte* data = pixels.data.release();
  return {std::bit_cast<uchar*>(data),
          size.width,
          size.height,
          stride,
          QImage::Format_RGBA8888_Premultiplied,
          [](void* info) { delete[] static_cast<std::byte*>(info); },
          data};
}

// frame scaled to fill box (crop) or to fit in it, never grown.
owl::image::Pixels scaled(owl::image::Pixels frame, QSize box, bool crop) {
  const double across =
      static_cast<double>(box.width()) / std::max(frame.size.width, 1);
  const double down =
      static_cast<double>(box.height()) / std::max(frame.size.height, 1);
  const double factor = crop ? std::max(across, down) : std::min(across, down);
  if (factor >= 1.0 || box.isEmpty()) return frame;
  const owl::image::Size size{
      std::max(1, static_cast<int>(std::lround(frame.size.width * factor))),
      std::max(1, static_cast<int>(std::lround(frame.size.height * factor)))};
  return owl::image::downscale(frame, size);
}

}  // namespace

/** The file and its frames, only ever touched on the worker. */
struct Playback {
  QString path;  // A local path, or a content URI as text.
  QFile file;
  QByteArray read;  // The file, when it can't be mapped.
  std::span<const std::byte> bytes;
  std::unique_ptr<owl::image::Animation> animation;
  bool broken = false;

  // Opens the file and the animation the first time; false when it can't.
  bool open() {
    if (animation) return true;
    if (broken) return false;
    file.setFileName(path);
    if (!file.open(QIODevice::ReadOnly)) {
      owl::core::applog::warning(
          owl::core::applog::kMedia, "animation: can't open {}: {}",
          path.toStdString(), file.errorString().toStdString());
      broken = true;
      return false;
    }
    if (uchar* mapped = file.map(0, file.size()); mapped != nullptr) {
      bytes = {std::bit_cast<const std::byte*>(mapped),
               static_cast<std::size_t>(file.size())};
    } else {
      read = file.readAll();
      bytes = std::as_bytes(std::span(read.constData(), read.size()));
    }
    auto opened = owl::image::openAnimation(bytes);
    if (!opened) {
      owl::core::applog::info(owl::core::applog::kMedia,
                              "animation: {} not played: {}",
                              path.toStdString(), opened.error().message);
      broken = true;
      return false;
    }
    animation = std::move(*opened);
    return true;
  }
};

AnimatedPicture::AnimatedPicture(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents, true);
  frame_timer_.setSingleShot(true);
  connect(&frame_timer_, &QTimer::timeout, this, [this] {
    due_ = true;
    advance();
  });
  look_timer_.setInterval(kLookEvery);
  connect(&look_timer_, &QTimer::timeout, this, &AnimatedPicture::reconsider);
}

AnimatedPicture::~AnimatedPicture() {
  // The place goes back to the next one waiting; frames the worker still
  // decodes come to an object that is gone and are dropped.
  give();
  auto& waiting = places().waiting;
  std::erase_if(waiting, [this](const QPointer<AnimatedPicture>& one) {
    return one.isNull() || one.data() == this;
  });
}

void AnimatedPicture::setSource(const QUrl& source) {
  if (source == source_) return;
  source_ = source;
  give();
  forget();
  setFailed(false);
  if (image_size_.isValid()) {
    image_size_ = {};
    emit imageSizeChanged();
  }
  frames_ = 0;
  loops_ = 0;
  if (source_.isEmpty()) {
    look_timer_.stop();
  } else {
    look_timer_.start();
  }
  emit sourceChanged();
  reconsider();
}

void AnimatedPicture::setPaused(bool paused) {
  if (paused == paused_) return;
  paused_ = paused;
  emit pausedChanged();
  reconsider();
}

void AnimatedPicture::setCrop(bool crop) {
  if (crop == crop_) return;
  crop_ = crop;
  fresh_ = !shown_.isNull();
  emit cropChanged();
  update();
}

bool AnimatedPicture::wanted() const {
  if (source_.isEmpty() || failed_ || paused_ || !on_screen_ || finished()) {
    return false;
  }
  const QString name =
      source_.isLocalFile() ? source_.toLocalFile() : source_.toString();
  return owl::media::formats::isAnimatedImage(name);
}

bool AnimatedPicture::finished() const {
  return loops_ > 0 && frames_ > 0 &&
         shown_count_ >= static_cast<long long>(frames_) * loops_;
}

bool AnimatedPicture::insideWindow() const {
  const QQuickWindow* shown_in = window();
  if (shown_in == nullptr || !isVisible() || width() <= 0 || height() <= 0) {
    return false;
  }
  const QRectF here = mapRectToScene(boundingRect());
  return here.intersects(QRectF(0, 0, shown_in->width(), shown_in->height()));
}

void AnimatedPicture::reconsider() {
  on_screen_ = insideWindow();
  if (wanted()) {
    take();
    return;
  }
  give();
  // Paused, or done with its loops, it keeps its frame while it is seen;
  // out of sight it lets the frames go.
  const bool keep = (paused_ || finished()) && on_screen_;
  if (!keep) forget();
}

void AnimatedPicture::wakeNext() {
  auto& shared = places();
  while (shared.playing < kMostPlaying && !shared.waiting.empty()) {
    const QPointer<AnimatedPicture> next = shared.waiting.front();
    shared.waiting.pop_front();
    if (next && !next->playing_ && next->wanted()) next->take();
  }
}

void AnimatedPicture::take() {
  if (playing_) return;
  auto& shared = places();
  if (shared.playing >= kMostPlaying) {
    const bool queued = std::ranges::any_of(
        shared.waiting,
        [this](const QPointer<AnimatedPicture>& one) { return one == this; });
    if (!queued) shared.waiting.emplace_back(this);
    return;
  }
  std::erase_if(shared.waiting, [this](const QPointer<AnimatedPicture>& one) {
    return one.isNull() || one.data() == this;
  });
  ++shared.playing;
  playing_ = true;
  emit playingChanged();
  // Back from a pause: the frame's time was cut, so the next one shows now.
  if (!shown_.isNull() && !frame_timer_.isActive()) due_ = true;
  if (ahead_.isNull() && !decoding_) decodeNext();
  advance();
}

void AnimatedPicture::give() {
  auto& shared = places();
  std::erase_if(shared.waiting, [this](const QPointer<AnimatedPicture>& one) {
    return one.isNull() || one.data() == this;
  });
  if (!playing_) return;
  playing_ = false;
  --shared.playing;
  frame_timer_.stop();
  emit playingChanged();
  wakeNext();
}

void AnimatedPicture::decodeNext() {
  if (decoding_) return;
  if (!playback_) {
    playback_ = std::make_shared<Playback>();
    playback_->path =
        source_.isLocalFile() ? source_.toLocalFile() : source_.toString();
  }
  decoding_ = true;
  const int generation = generation_;
  owl::external::qt::async::run(
      worker_, this,
      [playback = playback_, box = box(), crop = crop_]() -> Decoded {
        Decoded decoded;
        if (!playback->open()) return decoded;
        auto& animation = *playback->animation;
        auto frame = animation.next();
        if (!frame) {
          owl::core::applog::warning(
              owl::core::applog::kMedia, "animation: {} broke: {}",
              playback->path.toStdString(), frame.error().message);
          return decoded;
        }
        decoded.size = {animation.size().width, animation.size().height};
        decoded.frames = animation.frameCount();
        decoded.loops = animation.loops();
        decoded.duration = frame->duration;
        decoded.image = imageOf(scaled(std::move(frame->pixels), box, crop));
        return decoded;
      },
      [this, generation](Decoded decoded) {
        arrived(generation, std::move(decoded));
      });
}

void AnimatedPicture::arrived(int generation, Decoded decoded) {
  if (generation != generation_) return;  // Forgotten meanwhile.
  decoding_ = false;
  if (decoded.image.isNull()) {
    setFailed(true);
    give();
    forget();
    return;
  }
  frames_ = decoded.frames;
  loops_ = decoded.loops;
  if (decoded.size != image_size_) {
    image_size_ = decoded.size;
    emit imageSizeChanged();
  }
  const milliseconds duration =
      decoded.duration < kShortest ? kShortFrame : decoded.duration;
  if (shown_.isNull()) {
    // The first frame shows at once; its time starts now.
    shown_ = std::move(decoded.image);
    shown_count_ = 1;
    fresh_ = true;
    update();
    emit readyChanged();
    if (playing_) {
      frame_timer_.start(duration);
      decodeNext();
    }
    return;
  }
  ahead_ = std::move(decoded.image);
  ahead_duration_ = duration;
  advance();
}

void AnimatedPicture::advance() {
  if (!playing_ || !due_ || ahead_.isNull()) return;
  shown_ = std::exchange(ahead_, QImage());
  due_ = false;
  ++shown_count_;
  fresh_ = true;
  update();
  if (finished()) {
    // Played as many times as the file asks: it stays on the last frame.
    give();
    return;
  }
  frame_timer_.start(ahead_duration_);
  decodeNext();
}

void AnimatedPicture::forget() {
  ++generation_;
  playback_.reset();
  decoding_ = false;
  due_ = false;
  shown_count_ = 0;
  frame_timer_.stop();
  ahead_ = {};
  if (!shown_.isNull()) {
    shown_ = {};
    fresh_ = true;
    update();
    emit readyChanged();
  }
}

void AnimatedPicture::setFailed(bool failed) {
  if (failed == failed_) return;
  failed_ = failed;
  emit failedChanged();
}

QSize AnimatedPicture::box() const {
  const qreal ratio =
      window() != nullptr ? window()->effectiveDevicePixelRatio() : 1.0;
  return {std::max(1, static_cast<int>(std::ceil(width() * ratio))),
          std::max(1, static_cast<int>(std::ceil(height() * ratio)))};
}

QSGNode* AnimatedPicture::updatePaintNode(QSGNode* old,
                                          UpdatePaintNodeData* /*data*/) {
  auto* node = static_cast<QSGImageNode*>(old);
  if (shown_.isNull() || width() <= 0 || height() <= 0) {
    delete node;
    return nullptr;
  }
  if (node == nullptr) {
    node = window()->createImageNode();
    node->setOwnsTexture(true);
    node->setFiltering(QSGTexture::Linear);
    fresh_ = true;
  }
  if (fresh_) {
    node->setTexture(window()->createTextureFromImage(shown_));
    fresh_ = false;
  }
  const QSizeF picture = shown_.size();
  const QRectF here = boundingRect();
  if (crop_) {
    // Fills the item: the middle of the picture, its sides cut.
    const qreal factor = std::max(here.width() / picture.width(),
                                  here.height() / picture.height());
    const QSizeF cut(here.width() / factor, here.height() / factor);
    node->setSourceRect(QRectF((picture.width() - cut.width()) / 2,
                               (picture.height() - cut.height()) / 2,
                               cut.width(), cut.height()));
    node->setRect(here);
  } else {
    const qreal factor = std::min(here.width() / picture.width(),
                                  here.height() / picture.height());
    const QSizeF fit(picture.width() * factor, picture.height() * factor);
    node->setSourceRect(QRectF(QPointF(0, 0), picture));
    node->setRect(QRectF((here.width() - fit.width()) / 2,
                         (here.height() - fit.height()) / 2, fit.width(),
                         fit.height()));
  }
  return node;
}

void AnimatedPicture::geometryChange(const QRectF& now, const QRectF& before) {
  QQuickItem::geometryChange(now, before);
  if (now.size() != before.size()) update();
  reconsider();
}

void AnimatedPicture::itemChange(ItemChange change,
                                 const ItemChangeData& value) {
  QQuickItem::itemChange(change, value);
  if (change == ItemSceneChange || change == ItemVisibleHasChanged) {
    reconsider();
  }
}

}  // namespace owl::media::images

#include "moc_animatedpicture.cpp"  // IWYU pragma: keep

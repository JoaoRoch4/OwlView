// SPDX-License-Identifier: BSD-3-Clause

#include "seekpreview.h"

#include <QElapsedTimer>
#include <QMetaObject>
#include <algorithm>
#include <chrono>
#include <iterator>
#include <list>
#include <utility>

#include "applogcalls.h"
#include "framegrabber.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "resourceaddresses.h"
#include "streambuffer.h"
#include "thumbservice.h"
// The CPU's decoder comes with the app's own FFmpeg: on Android, and in the
// tests.
#ifdef OWL_SOFT_FRAMES
#include "softframes.h"
#endif

namespace owl::media::thumbs {

namespace {

/** Half the phone's width in either direction, at its 2x screen. */
constexpr QSize kRoom(640, 640);
/** The frames kept while the video is open: a finger goes back and forth. */
constexpr size_t kKept = 24;
/** Frames made ahead of the finger while it rests. */
constexpr int kAhead = 6;
/** The decoder closes when no finger drags for this long. */
constexpr unsigned long kIdleMs = 20'000;

/** The frame on show and the one before, for the provider. */
struct Shown {
  owl::core::Mutex mutex{"the seek preview's frame"};
  QImage image OWL_GUARDED_BY(mutex);
  quint64 number OWL_GUARDED_BY(mutex) = 0;
};
Shown& shown() {
  static Shown shown;
  return shown;
}

#ifdef OWL_SOFT_FRAMES
/** A video still coming from the web, for FFmpeg. */
class SideReader : public SoftFrames::Reader {
 public:
  explicit SideReader(std::shared_ptr<owl::connection::web::StreamSide> side)
      : side_(std::move(side)) {}
  [[nodiscard]] qint64 size() const override { return side_->size(); }
  qint64 read(qint64 at, char* to, qint64 most) override {
    return side_->read(at, to, most);
  }

 private:
  std::shared_ptr<owl::connection::web::StreamSide> side_;
};
#endif

}  // namespace

class SeekPreview::Frames {
 public:
  Frames(const Media& media,
         std::shared_ptr<owl::connection::web::StreamSide> side) {
    makes_ahead_ = media.fetch == nullptr;
#ifdef OWL_SOFT_FRAMES
    if (side) {
      soft_ = std::make_unique<SoftFrames>(
          std::make_unique<SideReader>(std::move(side)));
    } else if (media.source.isLocalFile()) {
      soft_ = std::make_unique<SoftFrames>(media.source.toLocalFile(),
                                           SoftFrames::Care::kQuick);
    }
    if (soft_ && soft_->isOpen()) return;
    soft_.reset();
#endif
    if (!media.fetch) grabber_ = std::make_unique<FrameGrabber>(media.source);
  }

  /** The key frame at ms; null when there is none. */
  QImage at(qint64 ms) {
    const qint64 key = find(ms);
    if (key < 0) return QImage();
    if (key != last_) {
      forward_ = key > last_;
      last_ = key;
      ahead_ = 0;
      edge_ = key;
    }
    return frame(key);
  }

  /**
   * With nobody asking: one more frame where the finger is heading, so it is
   * there when it gets to it; false when there are enough.
   */
  bool oneAhead() {
#ifdef OWL_SOFT_FRAMES
    if (!soft_ || !makes_ahead_ || ahead_ >= kAhead || last_ < 0) return false;
    const qint64 key = forward_ ? soft_->keyAfter(edge_) : edge_ - 1;
    const qint64 found = key < 0 ? -1 : soft_->findKey(key);
    if (found < 0 || found == edge_) return false;
    edge_ = found;
    ++ahead_;
    return !frame(found).isNull();
#else
    return false;
#endif
  }

 private:
  using Kept = std::pair<qint64, QImage>;

  qint64 find(qint64 ms) {
#ifdef OWL_SOFT_FRAMES
    if (soft_) return soft_->findKey(ms);
#endif
    return ms / 1000;  // FrameGrabber doesn't say which it gives.
  }

  /** The frame of find()'s last answer, key. */
  QImage frame(qint64 key) {
    const auto kept = std::ranges::find(kept_, key, &Kept::first);
    if (kept != kept_.end()) {
      kept_.splice(kept_.begin(), kept_, kept);
      return kept_.front().second;
    }
    QImage image;
#ifdef OWL_SOFT_FRAMES
    if (soft_) image = soft_->decode(kRoom);
#endif
    if (grabber_) image = grabber_->frame(key * 1000, kRoom.width());
    if (image.isNull()) return image;
    kept_.emplace_front(key, image);
    if (kept_.size() > kKept) kept_.pop_back();
    return image;
  }

#ifdef OWL_SOFT_FRAMES
  std::unique_ptr<SoftFrames> soft_;
#endif
  std::unique_ptr<FrameGrabber> grabber_;
  std::list<Kept> kept_; /**< By key frame, the last used first. */
  qint64 last_ = -1;     /**< The key frame last asked for. */
  bool forward_ = true;  /**< Where the finger was heading then. */
  /** Not over the network: those bytes are the video's to play. */
  bool makes_ahead_ = true;
  int ahead_ = 0;   /**< Made ahead of last_ so far, */
  qint64 edge_ = 0; /**< up to this key frame. */
};

SeekPreview::SeekPreview(QObject* parent) : QObject(parent) {
  thread_ = owl::async::thread<QThread>::create("seek", [this] { run(); });
  thread_->start();
}

SeekPreview::~SeekPreview() {
  {
    const owl::core::MutexLocker lock(&mutex_);
    quit_ = true;
    if (reading_) reading_->hangUp();
  }
  wake_.wakeOne();
  thread_.reset();  // Its frame ends first: it posts back to this.
}

void SeekPreview::setSource(const QUrl& source) {
  if (source == source_) return;
  source_ = source;
  emit sourceChanged();
  clear();
  {
    const owl::core::MutexLocker lock(&mutex_);
    release_ = true;
    if (reading_) reading_->hangUp();
  }
  wake_.wakeOne();
}

owl::media::playback::StreamBuffer* SeekPreview::stream() const {
  return stream_;
}

void SeekPreview::setStream(owl::media::playback::StreamBuffer* stream) {
  if (stream == stream_) return;
  stream_ = stream;
  emit streamChanged();
}

void SeekPreview::request(qint64 ms) {
  std::shared_ptr<owl::connection::web::StreamFetch> fetch =
      stream_ ? stream_->fetch() : nullptr;
  // A link's name needn't say it is a video; the player shows that it is.
  if (!fetch && owl::media::formats::mediaKindOf(
                    owl::library::database::sources::nameOf(source_)) !=
                    owl::media::formats::MediaKind::kVideo) {
    return;
  }
  // The processor is this preview's while a finger drags: no thumbnail starts
  // (ThumbService).
  if (!active_) {
    if (ThumbService* thumbs = ThumbService::instance()) {
      thumbs->borrowDecoder();
    }
  }
  active_ = true;
  {
    const owl::core::MutexLocker lock(&mutex_);
    wanted_ = {source_, std::move(fetch)};
    wanted_ms_ = qMax<qint64>(0, ms);
  }
  wake_.wakeOne();
}

void SeekPreview::clear() {
  if (active_) {
    if (ThumbService* thumbs = ThumbService::instance()) {
      thumbs->returnDecoder();
    }
  }
  active_ = false;
  if (!frame_.isEmpty()) {
    frame_.clear();
    emit frameChanged();
  }
  const owl::core::MutexLocker lock(&mutex_);
  wanted_ms_ = -1;
}

void SeekPreview::show(const QUrl& source, const QImage& image) {
  if (!active_ || source != source_) return;  // Ended, or another.
  quint64 number = 0;
  {
    Shown& now = shown();
    const owl::core::MutexLocker lock(&now.mutex);
    if (now.image.cacheKey() == image.cacheKey() && !frame_.isEmpty()) return;
    now.image = image;
    number = ++now.number;
  }
  frame_ = QUrl(QStringLiteral(OWL_SEEK_URL) + QString::number(number));
  emit frameChanged();
}

void SeekPreview::run() {
  std::unique_ptr<Frames> frames;
  Media open;  // What frames reads.
  int count = 0;
  qint64 spent_ms = 0;
  qint64 longest_ms = 0;
  bool more = false;  // A frame ahead of the finger may be made.
  for (;;) {
    Media media;
    qint64 ms = -1;
    bool release = false;
    std::shared_ptr<owl::connection::web::StreamSide> side;
    {
      const owl::core::MutexLocker lock(&mutex_);
      while (!quit_ && !release_ && wanted_ms_ < 0 && !more) {
        if (!frames) {
          wake_.wait(&mutex_);
        } else if (!wake_.wait(&mutex_, kIdleMs)) {
          release_ = true;
        }
      }
      if (quit_) return;
      release = std::exchange(release_, false);
      // Taken, not copied: the last to hold a StreamFetch waits for its
      // thread, and that is never the GUI's. A frame asked for since the
      // release stays for the next round.
      if (!release || wanted_ms_ < 0) {
        media = std::exchange(wanted_, {});
        ms = std::exchange(wanted_ms_, -1);
      }
      if (release) {
        media = {};
      } else if (ms < 0) {
        media = open;
      }
      // Another video, or another reading of the same link.
      if (release || !frames || media.source != open.source ||
          media.fetch != open.fetch) {
        reading_.reset();
        if (media.fetch) {
          reading_ =
              std::make_shared<owl::connection::web::StreamSide>(media.fetch);
        }
        side = reading_;
        release = release || frames != nullptr;
      }
    }
    if (release) {
      frames.reset();
      if (count > 0) {
        owl::core::applog::info(owl::core::applog::kMedia,
                                "seek preview: {} frames, {} ms each, {} ms "
                                "the longest",
                                count, spent_ms / count, longest_ms);
      }
      count = 0;
      spent_ms = 0;
      longest_ms = 0;
      open = {};
    }
    if (ms < 0) {
      more = more && frames && frames->oneAhead();
      continue;
    }
    const owl::async::Busy busy("seek preview");
    QElapsedTimer clock;
    clock.start();
    if (!frames) {
      frames = std::make_unique<Frames>(media, std::move(side));
      open = media;
      owl::core::applog::info(owl::core::applog::kMedia,
                              "seek preview: opened in {} ms", clock.restart());
    }
    const QImage image = frames->at(ms);
    more = true;
    if (image.isNull()) continue;
    ++count;
    spent_ms += clock.elapsed();
    longest_ms = std::max(longest_ms, clock.elapsed());
    QMetaObject::invokeMethod(
        this, [this, source = media.source, image] { show(source, image); },
        Qt::QueuedConnection);
  }
}

QImage SeekProvider::requestImage(const QString& id, QSize* size,
                                  const QSize& /*requested*/) {
  Shown& now = shown();
  const owl::core::MutexLocker lock(&now.mutex);
  // A number passed already: its successor is on its way.
  const QImage image = id.toULongLong() == now.number ? now.image : QImage();
  if (size) *size = image.size();
  return image;
}

}  // namespace owl::media::thumbs

#include "moc_seekpreview.cpp"  // IWYU pragma: keep

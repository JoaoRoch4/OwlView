// SPDX-License-Identifier: BSD-3-Clause

#include "thumbservice.h"

#include <owl/external/qt/async/thread.h>

#include <QBuffer>
#include <QByteArray>
#include <QByteArrayView>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirListing>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIODevice>
#include <QImageIOHandler>
#include <QImageReader>
#include <QMetaObject>
#include <QMutexLocker>
#include <QQuickTextureFactory>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimeZone>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <ranges>
#include <rfl/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "applogcalls.h"
#include "compressedtexture.h"
#include "framegrabber.h"
#include "gpuastc.h"
#include "gpuformats.h"
#include "imagefetch.h"
#include "linkanswer.h"
#include "linkresolver.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "powerstate.h"
#include "reduce/probe.hpp"
#include "resourceaddresses.h"
#include "statecodec.h"
#include "threadpriority.h"
#include "thumbpages.h"
#include "thumbprobe.h"

namespace owl::media::thumbs {

namespace {

/** The media notification's picture: Android shows a large icon at some 256 px.
 */
constexpr int kArtSide = 256;
/** The page table keeps this many sources, the most recently wanted. */
constexpr qsizetype kMaxFacts = 20000;
/** "No picture" is tried again after a day, as the IBH's "nothing loads". */
constexpr qint64 kRetrySeconds = qint64{24} * 60 * 60;
/**
 * When FrameGrabber learnt to decode past the hardware decoder in software
 * (2026-11-18 13:00 -04:00): a video past it found with no picture before
 * that is tried again at once, not a day later.
 */
constexpr qint64 kSoftFramesSince = 1795021200;
/**
 * When Qt's image readers stopped refusing pictures past 256 MB once decoded
 * (owl::media::formats::allowLargePictures, 0.1.75-beta; 2026-12-21 00:00
 * -03:00): such a picture found with no picture before that is tried again
 * at once, not a day later.
 */
constexpr qint64 kLargePicturesSince = 1797822000;
/** Qt's limit before then, in bytes (its PNG reader asks 4 a pixel). */
constexpr qint64 kQtPictureLimitBytes = qint64{256} << 20;
/**
 * Past this the oldest pages go, down to the second. A KTX2 page of 640 is
 * some 0.3 MB, and the user makes one for each file of the gallery (ThumbCache,
 * 2026-12-24): at 3 GB, some ten thousand, it stopped half way ("porque ele
 * fala que acabou o espaço", the same day). What really bounds them is the
 * phone's storage (kStorageLeft); this only keeps out a runaway.
 */
constexpr qint64 kPagesMaxBytes = static_cast<qint64>(16) << 30;
constexpr qint64 kPagesKeepBytes = static_cast<qint64>(14) << 30;
/** The pages made ahead, which nobody asked for, stop here. */
constexpr qint64 kAheadMostBytes = static_cast<qint64>(768) << 20;
/** makePage() leaves the phone this much storage. */
constexpr qint64 kStorageLeft = static_cast<qint64>(1024) << 20;
/** With the phone hot, nothing is made ahead for this long. */
constexpr std::chrono::seconds kAheadRest{60};
constexpr int kChangedDelayMs = 200;
/**
 * The page table is written this far apart: while a library's facts come it
 * changes all the time, and the whole file (600 KB) went to the flash every
 * second, 90 MB in 3 minutes (the phone, 2026-12-22). It is a cache: what a
 * killed app loses is read again from the sources.
 */
constexpr std::chrono::seconds kFactsWriteDelay{10};
constexpr int kSweepDelayMs = 15000;

/** thumbs/v3/facts.json (reflect-cpp), by key. */
struct SavedFact {
  double aspect = 0;
  int64_t duration = -1;
  bool none = false;                /**< No picture. */
  int64_t tried = 0;                /**< When none, or no facts, came (s). */
  int64_t used = 0;                 /**< When last wanted (s). */
  std::optional<std::string> image; /**< A page's picture. */
  int width = 0;                    /**< A video's size and frame rate. */
  int height = 0;
  double fps = 0;
  bool stale = false; /**< To be read again (ThumbService::redoAll()). */
};
using SavedFacts = std::map<std::string, SavedFact>;

QString cacheRoot() {
  return QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
}

/**
 * v5 since 2026-12-20 (one KTX2 page a source, the ASTC thumbnails plan);
 * facts.json stays in v3, whose facts still hold, and the sweep removes the
 * pages of v3 (WebP, before 2026-10-24) and v4 (BMP or WebP levels).
 */
QString oldHome() { return cacheRoot() + QStringLiteral("/thumbs/v5"); }
/**
 * Out of the app's cache since 2026-12-24 (the user: "Cria uma pasta para
 * colocar as thumbnails comprimidas para não estourar o cache"): Android
 * empties a cache past its share, and with it went up to 4 GB of pages that
 * take minutes to make. On Android the app's folder that no backup takes
 * (files/ is copied to the user's Google account, 25 MB at most, and the
 * playlists with it).
 */
QString pagesDir() {
  static const QString dir = [] {
#ifdef Q_OS_ANDROID
    const QString kept =
        QJniObject(QNativeInterface::QAndroidApplication::context().object())
            .callObjectMethod("getNoBackupFilesDir", "()Ljava/io/File;")
            .callObjectMethod("getAbsolutePath", "()Ljava/lang/String;")
            .toString();
    if (!kept.isEmpty()) return kept + QStringLiteral("/thumbs/v5");
#endif
    return QStandardPaths::writableLocation(
               QStandardPaths::AppLocalDataLocation) +
           QStringLiteral("/thumbs/v5");
  }();
  return dir;
}
QStringList oldPagesDirs() {
  return {cacheRoot() + QStringLiteral("/thumbs/v3"),
          cacheRoot() + QStringLiteral("/thumbs/v4")};
}

/** The square in the middle of image. */
QImage middleSquare(const QImage& image) {
  const int side = std::min(image.width(), image.height());
  return image.copy((image.width() - side) / 2, (image.height() - side) / 2,
                    side, side);
}

/** A source's key: the SHA-1 of its URL. */
QString keyOf(const QUrl& source) {
  return QString::fromLatin1(
      QCryptographicHash::hash(source.toString(QUrl::FullyEncoded).toUtf8(),
                               QCryptographicHash::Sha1)
          .toHex());
}

bool isPageFile(const QString& name) {
  return name.endsWith(QStringLiteral(".ktx2"));
}

/** A request's side: its longer one, levelFor's steps; kDefault unsized. */
int levelOfRequest(const QSize& requested) {
  return ThumbService::levelFor(
      std::max(requested.width(), requested.height()));
}

qint64 now() { return QDateTime::currentSecsSinceEpoch(); }

QImage fitted(const QImage& image, int side) {
  if (image.isNull() || std::max(image.width(), image.height()) <= side) {
    return image;
  }
  return image.scaled(side, side, Qt::KeepAspectRatio,
                      Qt::SmoothTransformation);
}

/** image as PNG bytes, in memory (the media notification's picture). */
QByteArray pngOf(const QImage& image) {
  QByteArray bytes;
  QBuffer buffer(&bytes);
  if (image.isNull() || !buffer.open(QIODevice::WriteOnly) ||
      !image.save(&buffer, "PNG")) {
    return {};
  }
  return bytes;
}

/** key's page as the media notification's picture, PNG; empty without one. */
QByteArray artOf(const QString& key) {
  // A 1x1 cap: whatever the page has is enough for the notification.
  const auto page = thumbpages::load(pagesDir(), key, kArtSide, QSize(1, 1),
                                     owl::texture::Gpu::kRgba8);
  return page ? pngOf(thumbpages::toImage(*page)) : QByteArray();
}

/**
 * Whether making source's picture opens a video decoder: not a picture, nor
 * a page (its picture is a download). The second decoding thread takes
 * only what doesn't.
 */
bool needsDecoder(const QUrl& source) {
  if (owl::connection::link::LinkResolver::isPage(source)) return false;
  return owl::media::formats::mediaKindOf(
             owl::library::database::sources::nameOf(source)) !=
         owl::media::formats::MediaKind::kImage;
}

}  // namespace

std::atomic<ThumbService*> ThumbService::instance_{nullptr};
std::atomic<int> ThumbService::generation_{0};

ThumbService::ThumbService(QObject* parent)
    : QObject(parent),
      facts_file_(QStringLiteral("thumbs/v3/facts.json"),
                  QStandardPaths::CacheLocation) {
  // One rename, on the same storage: the pages already made come along.
  if (thumbpages::moveFolder(oldHome(), pagesDir())) {
    owl::core::applog::info(owl::core::applog::kMedia,
                            "thumbs: the pages moved out of the cache");
  }
  QDir().mkpath(pagesDir());
  readers_.setMaxThreadCount(2);
  art_ = std::make_unique<NotificationArt>(&artOf);
  connect(art_.get(), &NotificationArt::made, this, &ThumbService::pictureMade);
  if (facts_file_.exists()) {
    // Timed on the phone before reading it off the GUI thread (item 46 of
    // docs/otimizacoes-2026-10-25.md): it is read before the QML loads.
    QElapsedTimer clock;
    clock.start();
    auto read = owl::core::readState<SavedFacts>(facts_file_);
    if (read) {
      for (const auto& [key, saved] : *read) {
        const QString k = QString::fromStdString(key);
        Facts facts{saved.aspect, saved.duration, saved.none, saved.tried,
                    saved.width,  saved.height,   saved.fps,  saved.stale};
        if (facts.no_picture && facts.tried < kSoftFramesSince &&
            facts.width > 0 &&
            !vreduce::fits(facts.width, facts.height, facts.fps)) {
          facts.no_picture = false;
          facts.tried = 0;
        }
        if (facts.no_picture && facts.tried < kLargePicturesSince &&
            qint64{facts.width} * facts.height * 4 > kQtPictureLimitBytes) {
          facts.no_picture = false;
          facts.tried = 0;
        }
        facts_.insert(k, facts);
        used_.insert(k, saved.used);
        if (saved.image) {
          remote_.insert(k, QString::fromStdString(*saved.image));
        }
      }
    }
    owl::core::applog::info(owl::core::applog::kMedia,
                            "thumbs: facts.json read in {} ms ({} facts)",
                            clock.elapsed(),
                            static_cast<long long>(facts_.size()));
  }
  // Runs only while this lives: facts_file_, declared after the members
  // snapshotFacts() reads, goes first. A method rather than the lambda's
  // body: in a lambda, the analyzer took QMutexLocker's null check on
  // &mutex_ for a captured this that may be null (clang-check, 2026-10-25).
  facts_file_.setSnapshot([this] { return snapshotFacts(); });
  facts_file_.setWriteDelay(kFactsWriteDelay);
  changed_timer_.setSingleShot(true);
  changed_timer_.setInterval(kChangedDelayMs);
  connect(&changed_timer_, &QTimer::timeout, this, [this] {
    emit factsChanged(std::exchange(changed_, {}));
    facts_file_.markDirty();
  });
  // Nice 10 (QThread::LowPriority does nothing on Linux): the lists scroll
  // while it decodes. The readers stay as they are: they serve what is on
  // screen.
  // A second thread for pictures and pages (2026-12-15): they need no video
  // decoder, so a video being made no longer holds the pictures back.
  constexpr std::array<std::pair<Lane, const char*>, kLanes> kThreads{
      {{Lane::kAll, "thumbs"},
       {Lane::kNoDecoder, "thumbs-2"},
       {Lane::kAhead, "thumbs-ahead"}}};
  for (std::size_t i = 0; i < kThreads.size(); ++i) {
    const Lane lane = kThreads[i].first;
    threads_[i] =
        owl::async::thread<QThread>::create(kThreads[i].second, [this, lane] {
          owl::core::lowerThisThread();
          run(lane);
        });
    threads_[i]->start();
  }
  // The pages' writer: UASTC is slow (seconds a page on the phone), so it
  // never holds a decoding thread, and it yields to everything else. The
  // encoder's own threads (half the cores, owl 0.20.0; the user, 2026-12-20:
  // "mais threads") are made from this one, and Linux gives them its nice.
  constexpr std::array<const char*, kEncoders> kWriters{"thumbs-ktx2",
                                                        "thumbs-ktx2-2"};
  for (std::size_t i = 0; i < kWriters.size(); ++i) {
    encoders_[i] = owl::async::thread<QThread>::create(kWriters[i], [this, i] {
      owl::core::lowerThisThread();
      encodeLoop(i);
    });
    encoders_[i]->start(QThread::LowestPriority);
  }
  if (auto* app =
          qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
    connect(app, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
              setOnScreen(state != Qt::ApplicationHidden &&
                          state != Qt::ApplicationSuspended);
            });
  }
  watch_timer_.setInterval(5000);
  connect(&watch_timer_, &QTimer::timeout, this, &ThumbService::watch);
  watch_timer_.start();
  QTimer::singleShot(kSweepDelayMs, this, [this] {
    owl::external::qt::async::start(readers_, "thumbs sweep",
                                    [this] { sweep(); });
  });
  instance_ = this;
}

ThumbService::~ThumbService() {
  ThumbService* self = this;
  instance_.compare_exchange_strong(self, nullptr);
  {
    const QMutexLocker lock(&mutex_);
    quit_ = true;
  }
  wake_.wakeAll();
  encode_wake_.wakeAll();
  for (auto& thread : threads_) thread.reset();
  for (auto& thread : encoders_) thread.reset();
  readers_.clear();
  readers_.waitForDone();
}

ThumbService* ThumbService::instance() { return instance_; }

QUrl ThumbService::sourceOfId(const QString& id) {
  return QUrl(QString::fromUtf8(QByteArray::fromBase64(
                  id.section(QLatin1Char('/'), 0, 0).toLatin1(),
                  QByteArray::Base64UrlEncoding)),
              QUrl::StrictMode);
}

QUrl ThumbService::imageUrl(const QUrl& source) {
  if (source.isEmpty()) return QUrl();
  if (owl::connection::link::LinkResolver::isPage(source)) {
    const ThumbService* self = instance();
    if (!self || !self->hasRemoteImage(source)) return QUrl();
  }
  // Base64url: QML's own decoding of the URL leaves it alone. It has no '/',
  // so a generation after one (redoAll) is told apart by the provider.
  QString address =
      QStringLiteral(OWL_THUMB_URL) +
      QString::fromLatin1(source.toString(QUrl::FullyEncoded)
                              .toUtf8()
                              .toBase64(QByteArray::Base64UrlEncoding |
                                        QByteArray::OmitTrailingEquals));
  if (const int generation = generation_; generation > 0) {
    address += QLatin1Char('/') + QString::number(generation);
  }
  return QUrl(address);
}

void ThumbService::redoAll() {
  // The removals go to the disk worker, not this (the GUI) thread (the
  // user, 2026-12-14: "passa o redoThumbs ... pro Worker"). Only the pages
  // from before now go: one the decoding thread makes from now on is a new
  // one, and stays, however late the worker gets to it.
  const QDateTime cutoff = QDateTime::currentDateTimeUtc();
  {
    const QMutexLocker lock(&mutex_);
    for (Facts& facts : facts_) {
      facts.no_picture = false;
      facts.tried = 0;
      // Their shapes and lengths too (the user, 2026-12-24: "quando for
      // refazer as thumbnails, já aproveita para refazer a metadata"): the
      // old ones stay on show until the file is read again.
      facts.stale = true;
    }
    encodes_.clear();
    most_.clear();
    ahead_.restart();
    if (pages_bytes_) pages_bytes_ = 0;
  }
  art_->clear();
  ++generation_;
  facts_file_.markDirty();
  disk_.post([cutoff] {
    const int gone = thumbpages::removeBefore(pagesDir(), cutoff);
    owl::core::applog::info(owl::core::applog::kMedia,
                            "thumbs: redo, {} pages removed", gone);
  });
}

void ThumbLevel::redoAll() {
  if (ThumbService* thumbs = ThumbService::instance()) thumbs->redoAll();
}

void ThumbLevel::raise(const QUrl& image) {
  if (ThumbService* thumbs = ThumbService::instance()) thumbs->raise(image);
}

void ThumbLevel::lower(const QUrl& image) {
  if (ThumbService* thumbs = ThumbService::instance()) thumbs->lower(image);
}

bool ThumbService::hasRemoteImage(const QUrl& page) const {
  const QString key = keyOf(page);
  const QMutexLocker lock(&mutex_);
  return remote_.contains(key);
}

ThumbService::Facts ThumbService::facts(const QUrl& source) const {
  const QString key = keyOf(source);
  const QMutexLocker lock(&mutex_);
  return facts_.value(key);
}

QByteArray ThumbService::pictureBytes(const QUrl& source) {
  if (source.isEmpty()) return {};
  return art_->bytes(source, keyOf(source));
}

void ThumbService::want(const QList<QUrl>& sources) {
  const qint64 time = now();
  const QMutexLocker lock(&mutex_);
  bool added = false;
  for (const QUrl& source : sources) {
    if (source.isEmpty() ||
        owl::connection::link::LinkResolver::isPage(source)) {
      continue;
    }
    const QString key = keyOf(source);
    used_.insert(key, time);
    // Over the network: not in the background (thumbprobe.h).
    if (!thumbprobe::readsLocally(source)) continue;
    // Probed already (a shape the metadata lacks comes with the picture; a
    // video probed before sizes were kept is probed again), nothing to show,
    // or a probe that learnt nothing today.
    const Facts known = facts_.value(key);
    const bool video = owl::media::formats::mediaKindOf(
                           owl::library::database::sources::nameOf(source)) ==
                       owl::media::formats::MediaKind::kVideo;
    if ((!known.stale && known.duration_ms >= 0 &&
         (!video || known.width > 0)) ||
        known.no_picture || time - known.tried < kRetrySeconds ||
        probing_.contains(key)) {
      continue;
    }
    probing_.insert(key);
    probes_.push_back(source);
    added = true;
  }
  if (added) wake_.wakeAll();  // Only kAll probes: one could be another.
}

void ThumbService::setRemoteImage(const QUrl& page, const QUrl& image) {
  if (!image.isValid() || image.isEmpty()) return;
  const QString address = image.toString(QUrl::FullyEncoded);
  {
    const QMutexLocker lock(&mutex_);
    QString& known = remote_[keyOf(page)];
    if (known == address) return;
    known = address;
  }
  tell(page);  // Its frame now has a picture to load.
}

void ThumbService::forget(const QUrl& source) {
  const QString key = keyOf(source);
  {
    const QMutexLocker lock(&mutex_);
    facts_.remove(key);
    used_.remove(key);
    remote_.remove(key);
  }
  {
    const QMutexLocker lock(&mutex_);
    most_.remove(key);
  }
  art_->forget(key);
  QFile::remove(thumbpages::path(pagesDir(), key));
  facts_file_.markDirty();
  tell(source);
}

void ThumbService::borrowDecoder() {
  const QMutexLocker lock(&mutex_);
  ++borrowed_;
  owl::core::applog::info(owl::core::applog::kMedia,
                          "thumbs: decoder lent ({})", borrowed_);
}

void ThumbService::returnDecoder() {
  {
    const QMutexLocker lock(&mutex_);
    if (borrowed_ > 0) --borrowed_;
    owl::core::applog::info(owl::core::applog::kMedia,
                            "thumbs: decoder back ({} lent)", borrowed_);
  }
  wake_.wakeAll();
}

ThumbResponse* ThumbService::respond(const std::shared_ptr<ThumbService>& self,
                                     const QUrl& source,
                                     const QSize& requested) {
  auto* response = new ThumbResponse(self, levelOfRequest(requested));
  const QString key = keyOf(source);
  {
    const QMutexLocker lock(&mutex_);
    used_.insert(key, now());
    noteAsked(source, key, response->level());
    const Facts known = facts_.value(key);
    if (known.no_picture && now() - known.tried < kRetrySeconds) {
      response->finish(QImage(), QStringLiteral("no picture"));
      return response;
    }
  }
  // Its page is read (or found missing) by a reader thread: never this one.
  owl::external::qt::async::start(
      readers_, "thumb read",
      [this, source, key, response] { serve(source, key, response); });
  return response;
}

QSize ThumbService::sourceSize(const QString& key) const {
  if (const auto most = most_.constFind(key); most != most_.cend()) {
    return QSize(*most, *most);
  }
  const Facts known = facts_.value(key);
  return known.width > 0 ? QSize(known.width, known.height) : QSize();
}

void ThumbService::serve(const QUrl& source, const QString& key,
                         ThumbResponse* response) {
  QSize size;
  {
    const QMutexLocker lock(&mutex_);
    // Made a moment ago, its page not written yet: the picture itself.
    size = sourceSize(key);
    const int most = size.isValid() ? std::max(size.width(), size.height())
                                    : thumbpages::kMax;
    const auto made = std::ranges::find(encodes_, key, &Encode::key);
    if (made != encodes_.end() &&
        std::max(made->picture.width(), made->picture.height()) >=
            std::min(response->level(), most)) {
      response->finish(fitted(made->picture, response->level()));
      return;
    }
  }
  auto page = thumbpages::load(pagesDir(), key, response->level(), size,
                               gpuformats::gpu());
  if (page) {
    if (page->format() != owl::texture::Gpu::kRgba8) {
      response->finish(
          std::make_shared<const owl::texture::KtxTex>(std::move(*page)));
    } else {
      response->finish(thumbpages::toImage(*page));
    }
    return;
  }
  // None yet, too small for this frame, or broken (removed): made anew.
  enqueue(source, key, response);
}

void ThumbService::enqueue(const QUrl& source, const QString& key,
                           ThumbResponse* response) {
  // Made on the decoding thread, in order_'s order; a second request for the
  // same source joins the first, in its place, and the larger side wins.
  const QMutexLocker lock(&mutex_);
  if (const auto it = jobs_.constFind(key); it != jobs_.cend()) {
    (*it)->waiting.append(response);
    (*it)->side = std::max((*it)->side, response->level());
    return;
  }
  auto job = std::make_shared<Job>();
  job->source = source;
  job->key = key;
  job->waiting.append(response);
  job->side = response->level();
  jobs_.insert(key, std::move(job));
  order_.add(key);
  // Both: the one woken may be the lane that can't take it.
  wake_.wakeAll();
}

void ThumbService::queueEncode(const QUrl& source, const QString& key,
                               const QImage& picture, bool ahead) {
  std::erase_if(encodes_, [&key](const Encode& e) { return e.key == key; });
  encodes_.push_back({source, key, picture, ahead});
  if (encodes_.size() > kMaxEncodes) encodes_.pop_front();
  // Both: the one woken may be the one that can't take it.
  encode_wake_.wakeAll();
}

std::deque<ThumbService::Encode>::iterator ThumbService::nextEncode(
    std::size_t at) {
  // The CPU's encoder has threads of its own: one page at a time there.
  // kSmall has only the thread it is on.
  if (at > 0 && !compress_ && (gpu_refused_ || !gpuformats::astcOnGpu())) {
    return encodes_.end();
  }
  const auto free = [this](const Encode& e) {
    return std::ranges::find(encoding_, e.key) == encoding_.end();
  };
  const auto asked = std::ranges::find_if(
      encodes_, [&](const Encode& e) { return !e.ahead && free(e); });
  return asked != encodes_.end() ? asked : std::ranges::find_if(encodes_, free);
}

void ThumbService::encodeLoop(std::size_t at) {
  for (;;) {
    Encode next;
    {
      QMutexLocker lock(&mutex_);
      auto found = nextEncode(at);
      while (!quit_ && found == encodes_.end()) {
        encode_wake_.wait(&mutex_);
        found = nextEncode(at);
      }
      if (quit_) return;
      // It stays in the queue until it is written: a frame asking meanwhile
      // gets the picture from there (serve()).
      next = *found;
      encoding_[at] = next.key;
    }
    const auto written = writePage(next);
    {
      const QMutexLocker lock(&mutex_);
      encoding_[at].clear();
      // A larger picture queued meanwhile stays, to be written too.
      std::erase_if(encodes_, [&next](const Encode& e) {
        return e.key == next.key &&
               e.picture.cacheKey() == next.picture.cacheKey();
      });
      if (written && pages_bytes_) *pages_bytes_ += *written;
    }
    encode_wake_.wakeAll();
    wake_.wakeAll();  // Room for one more made ahead.
    if (!written) continue;
    art_->forget(next.key);  // A better picture now.
    tell(next.source);       // The notification may show it now.
  }
}

std::optional<qint64> ThumbService::writePage(const Encode& page) {
  const owl::async::Busy busy("write a ktx2", std::chrono::seconds(60));
  QElapsedTimer took;
  took.start();
  // ASTC made on the GPU for a GPU that samples it; the CPU's UASTC when
  // there is no encoder, or when it fails.
  const bool small = compress_;
  bool gpu = !small && gpuformats::astcOnGpu() && GpuAstc::shared().ready();
  if (!small && !gpu && page.ahead) {
    // The encoder is gone since this was queued (the GPU hung or was reset):
    // nobody waits for it, so not on the CPU, and nothing more ahead.
    const QMutexLocker lock(&mutex_);
    gpu_refused_ = true;
    ahead_.giveBack(page.source);
    return std::nullopt;
  }
  auto written = thumbpages::keep(pagesDir(), page.key, page.picture,
                                  small ? thumbpages::Encoder::kSmall
                                  : gpu ? thumbpages::Encoder::kGpu
                                        : thumbpages::Encoder::kCpu);
  if (!written && gpu) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "thumbs: ktx2 on the GPU failed: {}",
                               written.error());
    {
      const QMutexLocker lock(&mutex_);
      // Off the screen Android may take the GPU away: asked again once back.
      if (on_screen_) {
        gpu_refused_ = true;
      } else {
        stopped_off_screen_ = true;
      }
      if (page.ahead) ahead_.giveBack(page.source);
    }
    // Nobody waits for one made ahead: not worth the CPU's minute.
    if (page.ahead) return std::nullopt;
    gpu = false;
    written = thumbpages::keep(pagesDir(), page.key, page.picture);
  }
  if (!written) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "thumbs: ktx2 not written: {}", written.error());
    return std::nullopt;
  }
  owl::core::applog::info(
      owl::core::applog::kMedia, "thumbs: ktx2 {}x{} {} B in {} ms ({}{})",
      page.picture.width(), page.picture.height(), *written, took.elapsed(),
      small ? "ASTC 6x6 on the CPU"
      : gpu ? "ASTC on the GPU"
            : "UASTC on the CPU",
      page.ahead ? ", ahead" : "");
  return *written;
}

void ThumbService::setGallery(const QList<QUrl>& sources) {
  // Off the GUI thread: thousands of names to look at.
  disk_.post([this, sources] {
    std::vector<AheadPlan::Item> gallery;
    gallery.reserve(static_cast<std::size_t>(sources.size()));
    for (const QUrl& source : sources) {
      if (!thumbprobe::readsLocally(source)) continue;
      gallery.push_back({source, needsDecoder(source)});
    }
    {
      const QMutexLocker lock(&mutex_);
      ahead_.setGallery(std::move(gallery));
    }
    wake_.wakeAll();
  });
}

void ThumbService::setPlaying(bool playing) {
  {
    const QMutexLocker lock(&mutex_);
    if (playing_ == playing) return;
    playing_ = playing;
  }
  wake_.wakeAll();
}

void ThumbService::setOnScreen(bool on_screen) {
  {
    const QMutexLocker lock(&mutex_);
    if (on_screen_ == on_screen) return;
    on_screen_ = on_screen;
    stopped_off_screen_ = false;
  }
  wake_.wakeAll();
}

void ThumbService::noteAsked(const QUrl& source, const QString& key,
                             int level) {
  const bool first = !asked_.isValid();
  asked_.start();
  ahead_.seen(source);
  int& side = asked_sides_[facts_.value(key).aspect >= 1 ? 0 : 1];
  side = std::max(side, level);
  if (first) wake_.wakeAll();
}

int ThumbService::sideAhead(const QString& key) const {
  const bool wide = facts_.value(key).aspect >= 1;
  const int side = asked_sides_[wide ? 0 : 1];
  return side > 0 ? side : asked_sides_[wide ? 1 : 0];
}

std::optional<std::chrono::milliseconds> ThumbService::aheadPause(
    Lane lane) const {
  // While makePage() has every core, they are its.
  if (lane == Lane::kNoDecoder || !asked_.isValid() || !paging_.isEmpty()) {
    return std::nullopt;
  }
  AheadConditions as_is;
  as_is.work_waiting = !jobs_.empty() || !probes_.empty();
  // A preview has the decoder, and somebody looks at it.
  as_is.playing = playing_ || borrowed_ > 0;
  as_is.quick = compress_ || (!gpu_refused_ && gpuformats::astcOnGpu());
  as_is.on_screen = on_screen_;
  as_is.stopped_off_screen = stopped_off_screen_;
  as_is.pages_waiting = static_cast<int>(encodes_.size());
  as_is.bytes = pages_bytes_;
  as_is.most_bytes = kAheadMostBytes;
  as_is.since_asked = std::chrono::milliseconds(asked_.elapsed());
  as_is.rest = std::chrono::milliseconds(ahead_rest_.remainingTime());
  return aheadWait(as_is);
}

QList<QUrl> ThumbService::withoutPage() const {
  std::vector<QUrl> gallery;
  QHash<QString, Facts> facts;
  {
    const QMutexLocker lock(&mutex_);
    gallery = ahead_.sources();
    facts = facts_;
  }
  // One listing, not a look at the disk for each of thousands.
  QSet<QString> pages;
  for (const QDirListing::DirEntry& entry :
       QDirListing(pagesDir(), QDirListing::IteratorFlag::FilesOnly)) {
    pages.insert(entry.fileName());
  }
  QList<QUrl> missing;
  for (const QUrl& source : gallery) {
    const QString key = keyOf(source);
    const Facts known = facts.value(key);
    if (known.no_picture && now() - known.tried < kRetrySeconds) continue;
    if (pages.contains(QFileInfo(thumbpages::path(pagesDir(), key)).fileName()))
      continue;
    missing.append(source);
  }
  return missing;
}

std::expected<qint64, QString> ThumbService::encodePage(const QString& key,
                                                        const QImage& picture) {
  using thumbpages::Encoder;
  if (compress_) {
    return thumbpages::keep(pagesDir(), key, picture, Encoder::kSmall);
  }
  // Off the screen Android may take the GPU away.
  const bool on_screen = [this] {
    const QMutexLocker lock(&mutex_);
    return on_screen_;
  }();
  if (on_screen && !gpu_refused_ && gpuformats::astcOnGpu() &&
      !gpu_paging_.test_and_set()) {
    std::expected<qint64, QString> written =
        std::unexpected(QStringLiteral("no encoder"));
    if (GpuAstc::shared().ready()) {
      written = thumbpages::keep(pagesDir(), key, picture, Encoder::kGpu);
    }
    gpu_paging_.clear();
    if (written) return written;
  }
  return thumbpages::keep(pagesDir(), key, picture, Encoder::kThisCore);
}

ThumbService::PageMade ThumbService::makePage(const QUrl& source) {
  const QString key = keyOf(source);
  int side = 0;
  {
    const QMutexLocker lock(&mutex_);
    if (pages_bytes_.value_or(0) >= kPagesKeepBytes) return PageMade::kFull;
    // A lane has it: its page is on the way.
    if (std::ranges::find(making_, key) != making_.end()) {
      return PageMade::kMade;
    }
    paging_.insert(key);
    side = sideAhead(key);
  }
  if (side <= 0) side = kDefault;
  PageMade result = PageMade::kNoPicture;
  if (QStorageInfo(pagesDir()).bytesAvailable() < kStorageLeft) {
    result = PageMade::kNoStorage;
  } else if (const QImage top = make(source, key, Purpose::kPage, side);
             !top.isNull()) {
    const auto written = encodePage(key, top);
    if (written) {
      result = PageMade::kMade;
      const QMutexLocker lock(&mutex_);
      if (pages_bytes_) *pages_bytes_ += *written;
    } else {
      owl::core::applog::warning(owl::core::applog::kMedia,
                                 "thumbs: page not written: {}",
                                 written.error());
    }
  }
  {
    const QMutexLocker lock(&mutex_);
    paging_.remove(key);
  }
  wake_.wakeAll();  // A frame may have asked for it meanwhile.
  return result;
}

QUrl ThumbService::takeAhead(Lane lane) {
  for (;;) {
    QUrl source = ahead_.take(lane == Lane::kAll);
    if (source.isEmpty()) return source;
    const QString key = keyOf(source);
    const Facts known = facts_.value(key);
    if (known.no_picture && now() - known.tried < kRetrySeconds) continue;
    if (std::ranges::find(making_, key) != making_.end()) continue;
    return source;
  }
}

bool ThumbService::powerAllowsAhead() {
  bool on_screen = true;
  {
    const QMutexLocker lock(&mutex_);
    on_screen = on_screen_;
  }
  if (!on_screen && !owl::android::app::charging()) {
    const QMutexLocker lock(&mutex_);
    if (!on_screen_) stopped_off_screen_ = true;
    return false;
  }
  if (owl::android::app::hot()) {
    const QMutexLocker lock(&mutex_);
    ahead_rest_.setRemainingTime(kAheadRest);
    return false;
  }
  return true;
}

void ThumbService::makeAhead(const QUrl& source, const QString& key) {
  if (!thumbpages::find(pagesDir(), key).isEmpty()) return;
  if (!powerAllowsAhead()) {
    const QMutexLocker lock(&mutex_);
    ahead_.giveBack(source);
    return;
  }
  int side = 0;
  {
    const QMutexLocker lock(&mutex_);
    side = sideAhead(key);
  }
  const QImage top = make(source, key, Purpose::kAhead, side);
  // A frame came to it meanwhile: this picture, unless it needs a larger one.
  std::shared_ptr<Job> job;
  {
    const QMutexLocker lock(&mutex_);
    const auto waiting = jobs_.constFind(key);
    if (waiting != jobs_.cend() && (*waiting)->side <= side) {
      job = jobs_.take(key);
      order_.remove(key);
    }
  }
  if (job) answer(*job, top);
}

void ThumbService::answer(Job& job, const QImage& top) {
  QList<ThumbResponse*> waiting;
  {
    const QMutexLocker lock(&mutex_);
    waiting = std::exchange(job.waiting, {});
  }
  for (ThumbResponse* response : std::as_const(waiting)) {
    response->finish(fitted(top, response->level()),
                     top.isNull() ? QStringLiteral("no picture") : QString());
  }
}

void ThumbService::raise(const QUrl& image) {
  const QUrl source = sourceOfId(image.path().mid(1));
  if (source.isEmpty()) return;
  const QString key = keyOf(source);
  const QMutexLocker lock(&mutex_);
  order_.raise(key);  // No wake: it adds no work.
}

void ThumbService::lower(const QUrl& image) {
  const QUrl source = sourceOfId(image.path().mid(1));
  if (source.isEmpty()) return;
  const QString key = keyOf(source);
  const QMutexLocker lock(&mutex_);
  order_.lower(key);
  // Off the screen: its page isn't written now (made again when shown).
  std::erase_if(encodes_,
                [&key](const Encode& e) { return e.key == key && !e.ahead; });
}

void ThumbService::cancel(ThumbResponse* response) {
  bool dropped = false;
  {
    const QMutexLocker lock(&mutex_);
    for (auto it = jobs_.begin(); it != jobs_.end(); ++it) {
      if (!(*it)->waiting.removeOne(response)) continue;
      // Scrolled away before its turn: the source goes back to waiting
      // until a frame shows it again (the IBH's queue).
      if ((*it)->waiting.isEmpty()) {
        order_.remove(it.key());
        jobs_.erase(it);
      }
      dropped = true;
      break;
    }
    if (dropped && jobs_.isEmpty()) wake_.wakeAll();  // The ones ahead again.
  }
  // One being read or made finishes by itself.
  if (dropped) response->finish(QImage(), QStringLiteral("cancelled"));
}

bool ThumbService::mayTake(Lane lane, const Job& job) const {
  // Never one another lane is making: both would write its pages.
  return laneTakes(lane, needsDecoder(job.source)) &&
         !paging_.contains(job.key) &&
         std::ranges::find(making_, job.key) == making_.end();
}

bool ThumbService::hasWork(Lane lane) const {
  if (lane == Lane::kAll) {
    if (borrowed_ > 0) return false;
    if (!probes_.empty()) return true;
  }
  return std::ranges::any_of(jobs_, [&](const std::shared_ptr<Job>& job) {
    return mayTake(lane, *job);
  });
}

std::shared_ptr<ThumbService::Job> ThumbService::takeJob(Lane lane) {
  const QString key = order_.takeIf([&](const QString& candidate) {
    const auto job = jobs_.constFind(candidate);
    return job != jobs_.cend() && mayTake(lane, **job);
  });
  return key.isEmpty() ? nullptr : jobs_.take(key);
}

void ThumbService::run(Lane lane) {
  const auto at = static_cast<std::size_t>(lane);
  for (;;) {
    std::shared_ptr<Job> job;
    QUrl probe;
    QUrl ahead;
    int side = 0;
    {
      QMutexLocker lock(&mutex_);
      while (!quit_ && !hasWork(lane)) {
        const auto pause = aheadPause(lane);
        if (pause && pause->count() == 0) ahead = takeAhead(lane);
        if (!ahead.isEmpty()) break;
        if (pause && pause->count() > 0) {
          wake_.wait(&mutex_, QDeadlineTimer(*pause));
        } else {
          wake_.wait(&mutex_);
        }
      }
      if (quit_) return;
      if (ahead.isEmpty()) job = takeJob(lane);
      making_ahead_[at] = !ahead.isEmpty();
      if (!ahead.isEmpty()) {
        making_[at] = keyOf(ahead);
      } else if (job) {
        making_[at] = job->key;
        side = job->side;
      } else {
        // Only kAll learns facts: a probe may open a video.
        probe = probes_.front();
        probes_.pop_front();
        probing_.remove(keyOf(probe));
        making_[at] = QStringLiteral("probe ") + keyOf(probe);
      }
      making_since_[at] = now() * 1000;
    }
    // One slow link or a long video may take a while; more is worth a line.
    const owl::async::Busy busy(!ahead.isEmpty() ? "make a thumbnail ahead"
                                : job            ? "make a thumbnail"
                                                 : "probe a file",
                                std::chrono::seconds(30));
    if (!ahead.isEmpty()) {
      makeAhead(ahead, keyOf(ahead));
      {
        const QMutexLocker lock(&mutex_);
        making_[at].clear();
      }
      wake_.wakeAll();
      continue;
    }
    if (!job) {
      QElapsedTimer took;
      took.start();
      make(probe, keyOf(probe), Purpose::kProbe, 0);
      // A slow one holds every picture on screen back (2026-11-18: probes
      // of 40 s each): where it was, never the whole address.
      if (took.elapsed() > 2000) {
        owl::core::applog::info(owl::core::applog::kMedia,
                                "thumbs: probe of {}://{} took {} ms",
                                probe.scheme(), probe.host(), took.elapsed());
      }
      {
        const QMutexLocker lock(&mutex_);
        making_[at].clear();
        if (probes_.empty()) wake_.wakeAll();  // The ones ahead now.
      }
      continue;
    }
    QElapsedTimer took;
    took.start();
    const QImage top = make(job->source, job->key, Purpose::kFrame, side);
    if (took.elapsed() > 2000) {
      // The file's name too, never its folders or query (2026-12-16, the
      // user: "O app precisa de mais log"), and whether it made one.
      owl::core::applog::info(owl::core::applog::kMedia,
                              "thumbs: picture of {}://{} {} took {} ms{}",
                              job->source.scheme(), job->source.host(),
                              job->source.fileName(), took.elapsed(),
                              top.isNull() ? ", no picture" : "");
    }
    answer(*job, top);
    {
      const QMutexLocker lock(&mutex_);
      making_[at].clear();
    }
    // The other lane may have left this key's next request to it.
    wake_.wakeAll();
  }
}

ThumbService::QueueState ThumbService::queueState() const {
  const QMutexLocker lock(&mutex_);
  QueueState state;
  state.waiting = static_cast<int>(order_.size());
  state.onScreen = static_cast<int>(order_.raisedCount());
  state.probes = static_cast<int>(probes_.size());
  state.decoderLent = borrowed_;
  state.answersOpen = ThumbResponse::openCount();
  for (std::size_t i = 0; i < making_.size(); ++i) {
    // Not the ones ahead: a line each 5 s for as long as they last.
    if (making_[i].isEmpty() || making_ahead_[i]) continue;
    if (!state.making.isEmpty()) state.making += QStringLiteral(" + ");
    state.making += making_[i];
    state.makingForMs =
        std::max(state.makingForMs, now() * 1000 - making_since_[i]);
  }
  return state;
}

void ThumbService::watch() {
  const QueueState queue = queueState();
  QString state;
  if (queue.waiting > 0 || queue.probes > 0 || queue.decoderLent > 0 ||
      !queue.making.isEmpty() || queue.answersOpen > 0) {
    const QString doing = queue.making.isEmpty()
                              ? QStringLiteral("idle")
                              : QStringLiteral("making %1 for %2 s")
                                    .arg(queue.making.left(14))
                                    .arg(queue.makingForMs / 1000);
    state = QStringLiteral(
                "%1 waiting (%2 on screen), %3 probes, decoder lent %4, "
                "%5 answers open, %6")
                .arg(queue.waiting)
                .arg(queue.onScreen)
                .arg(queue.probes)
                .arg(queue.decoderLent)
                .arg(queue.answersOpen)
                .arg(doing);
  }
  if (state == watched_) return;
  watched_ = state;
  owl::core::applog::info(owl::core::applog::kMedia, "thumbs: {}",
                          state.isEmpty() ? QStringLiteral("all done") : state);
}

QImage ThumbService::make(const QUrl& source, const QString& key,
                          Purpose purpose, int side) {
  const bool probe = purpose == Purpose::kProbe;
  Facts facts;
  QString remote;
  {
    const QMutexLocker lock(&mutex_);
    facts = facts_.value(key);
    remote = remote_.value(key);
  }
  QImage top;
  if (owl::connection::link::LinkResolver::isPage(source)) {
    // A page's length comes from yt-dlp; its picture from the address it
    // gave.
    if (probe || remote.isEmpty()) return QImage();
    const QUrl address(remote);
    QImage fetched = owl::connection::web::imagefetch::fetch(
        address.adjusted(QUrl::RemoveFragment));
    // A song's: the album's cover, without what YouTube puts at its sides.
    if (address.fragment() == QLatin1String(owl::connection::link::kSquare)) {
      fetched = middleSquare(fetched);
    }
    if (!fetched.isNull()) {
      facts.width = fetched.width();  // pageSide()'s cap
      facts.height = fetched.height();
    }
    top = fitted(fetched, side);
  } else if (owl::media::formats::mediaKindOf(
                 owl::library::database::sources::nameOf(source)) ==
             owl::media::formats::MediaKind::kImage) {
    QImageReader reader(source.isLocalFile() ? source.toLocalFile()
                                             : source.toString());
    reader.setAutoTransform(true);
    const bool turned =
        reader.transformation() & QImageIOHandler::TransformationRotate90;
    QSize size = reader.size();
    if (turned) size.transpose();
    if (size.isValid()) {
      facts.aspect = static_cast<double>(size.width()) / size.height();
      facts.width = size.width();    // pageSide()'s cap (only videos' is
      facts.height = size.height();  // read elsewhere: knownHeavy)
    }
    facts.duration_ms = 0;
    if (!probe) {
      // Decoded straight at the page's size (JPEG decodes at a fraction).
      if (size.isValid() && std::max(size.width(), size.height()) > side) {
        QSize scaled = size.scaled(side, side, Qt::KeepAspectRatio);
        if (turned) scaled.transpose();  // The reader scales, then turns.
        reader.setScaledSize(scaled);
      }
      top = reader.read();
    }
  } else {
    FrameGrabber grabber(source);
    if (grabber.isOpen()) {
      if (grabber.durationMs() >= 0) facts.duration_ms = grabber.durationMs();
      const QSize size = grabber.videoSize();
      if (size.isValid()) {
        facts.aspect = static_cast<double>(size.width()) / size.height();
        facts.width = size.width();
        facts.height = size.height();
        facts.fps = grabber.frameRate();
      }
      if (!probe) {
        // The key frame nearest 30% of the way in (the user's choice,
        // 2026-10-24; the opening one, 100 ms in, since 2026-10-16). Even
        // past the hardware decoder (more than 1920 × 1088 here): one frame,
        // made once, is cheap enough on the CPU. The retriever doesn't fall
        // back to it (a 4K or 2560 × 1080 video had no thumbnail,
        // 2026-11-18): FrameGrabber decodes it with FFmpeg (SoftFrames).
        const qint64 at =
            facts.duration_ms > 0 ? facts.duration_ms * 3 / 10 : 0;
        if (purpose == Purpose::kPage) {
          top = grabber.softFrame(at, side);
          if (top.isNull()) {
            const QMutexLocker one(&one_decoder_);
            top = grabber.frame(at, side);
          }
        } else {
          top = grabber.frame(at, side);
        }
        if (top.isNull()) top = fitted(grabber.coverArt(), side);
      }
    }
  }
  if (!top.isNull()) {
    if (facts.aspect <= 0) {
      facts.aspect = static_cast<double>(top.width()) / top.height();
    }
    {
      const QMutexLocker lock(&mutex_);
      // Less than asked: all it has (cover art, a small picture), so a
      // larger frame doesn't make it again at every load.
      if (const int got = std::max(top.width(), top.height()); got < side) {
        most_.insert(key, got);
      }
      if (purpose != Purpose::kPage) {
        queueEncode(source, key, top, purpose == Purpose::kAhead);
      }
    }
    facts.no_picture = false;
  } else if (!probe) {
    facts.no_picture = true;
    facts.tried = now();
  } else if (facts.duration_ms < 0 ||
             (facts.width <= 0 &&
              owl::media::formats::mediaKindOf(
                  owl::library::database::sources::nameOf(source)) ==
                  owl::media::formats::MediaKind::kVideo)) {
    facts.tried = now();  // Unreadable: not probed again for a day.
  }
  facts.stale = false;  // Read just now.
  noteFacts(source, key, facts);
  return top;
}

void ThumbService::noteFacts(const QUrl& source, const QString& key,
                             const Facts& facts) {
  {
    const QMutexLocker lock(&mutex_);
    const Facts known = facts_.value(key);
    if (known.aspect == facts.aspect &&
        known.duration_ms == facts.duration_ms &&
        known.no_picture == facts.no_picture && known.tried == facts.tried &&
        known.width == facts.width && known.fps == facts.fps &&
        known.stale == facts.stale) {
      return;
    }
    facts_.insert(key, facts);
  }
  tell(source);
}

void ThumbService::tell(const QUrl& source) {
  // Told to the lists in batches, on the GUI thread.
  QMetaObject::invokeMethod(
      this,
      [this, source] {
        changed_.append(source);
        if (!changed_timer_.isActive()) changed_timer_.start();
      },
      Qt::QueuedConnection);
}

owl::core::StateFile::Serializer ThumbService::snapshotFacts() {
  // Here, on the GUI thread and under the lock, only copies, which Qt shares
  // (a reference count each): neither it nor the decoding thread waits on up
  // to kMaxFacts sorts and conversions (2026-10-25,
  // docs/otimizacoes-2026-10-25.md, item 5). The next write to a hash then
  // detaches it, once per snapshot.
  QHash<QString, Facts> facts;
  QHash<QString, QString> remote;
  QHash<QString, qint64> used;
  {
    const QMutexLocker lock(&mutex_);
    facts = facts_;
    remote = remote_;
    used = used_;
  }
  // The picking and the strings run inside the Serializer, on the writing
  // thread: on the GUI thread they took 35 ms for 4757 facts, 134 at most, at
  // every write (the phone, 2026-12-22).
  return [facts = std::move(facts), remote = std::move(remote),
          used = std::move(used)] {
    QList<QString> keys = used.keys();
    for (auto it = facts.cbegin(); it != facts.cend(); ++it) {
      if (!used.contains(it.key())) keys.append(it.key());
    }
    if (keys.size() > kMaxFacts) {
      // The most recently wanted ones; their order doesn't matter (the file is
      // by key), so no full sort.
      std::nth_element(keys.begin(), keys.begin() + kMaxFacts, keys.end(),
                       [&used](const QString& a, const QString& b) {
                         return used.value(a) > used.value(b);
                       });
      keys.resize(kMaxFacts);
    }
    SavedFacts state;
    for (const QString& key : std::as_const(keys)) {
      const Facts fact = facts.value(key);
      SavedFact saved{fact.aspect, fact.duration_ms, fact.no_picture,
                      fact.tried,  used.value(key),  std::nullopt,
                      fact.width,  fact.height,      fact.fps};
      if (const auto image = remote.constFind(key); image != remote.cend()) {
        saved.image = image->toStdString();
      }
      saved.stale = fact.stale;
      state.emplace(key.toStdString(), std::move(saved));
    }
    return owl::core::writeState(std::move(state))();
  };
}

void ThumbService::sweep() {
  // The thumbnails from before this service (thumbnails/<sha1>.jpg, then
  // -640.jpg): made again here, as pages. The scene and seek previews' files
  // there stay. And v3's pages (before 2026-10-24), made again in v4 as
  // they are asked for.
  static const QRegularExpression kOld(
      QStringLiteral("^[0-9a-f]{40}(-640)?\\.jpg$"));
  int old = 0;
  for (const QString& dir : oldPagesDirs()) old += thumbpages::removeOld(dir);
  // Pages the move left in the cache: made again as they are shown.
  QDir(oldHome()).removeRecursively();
  for (const QDirListing::DirEntry& entry :
       QDirListing(cacheRoot() + QStringLiteral("/thumbnails"),
                   QDirListing::IteratorFlag::FilesOnly)) {
    if (kOld.match(entry.fileName()).hasMatch() &&
        QFile::remove(entry.filePath())) {
      ++old;
    }
  }
  // Past the budget, the pages least recently made go.
  qint64 total = 0;
  std::vector<std::pair<qint64, QString>> files;

  for (const QDirListing::DirEntry& entry :
       QDirListing(pagesDir(), QDirListing::IteratorFlag::FilesOnly)) {
    if (entry.fileName().endsWith(QStringLiteral(".part"))) {
      QFile::remove(entry.filePath());  // A write cut short.
      continue;
    }
    if (!isPageFile(entry.fileName())) continue;
    total += entry.size();
    files.emplace_back(entry.lastModified(QTimeZone::UTC).toMSecsSinceEpoch(),
                       entry.filePath());
  }
  int gone = 0;
  if (total > kPagesMaxBytes) {
    std::sort(files.begin(), files.end());
    for (const auto& [time, path] : files) {
      if (total <= kPagesKeepBytes) break;
      const qint64 size = QFileInfo(path).size();
      if (QFile::remove(path)) {
        total -= size;
        ++gone;
      }
    }
  }
  owl::core::applog::info(owl::core::applog::kMedia,
                          "thumbs: {} old thumbnails removed, {} pages past "
                          "the budget, {} MB of pages",
                          old, gone, total >> 20);
  {
    const QMutexLocker lock(&mutex_);
    pages_bytes_ = total;
  }
  wake_.wakeAll();  // The ones ahead waited for the count.
}

QQuickTextureFactory* ThumbResponse::textureFactory() const {
  // A page in ASTC goes to the GPU as it is; a picture, as Qt uploads one.
  if (texture_) return new CompressedTextureFactory(texture_);
  return QQuickTextureFactory::textureFactoryForImage(image_);
}

void ThumbResponse::finish(
    std::shared_ptr<const owl::texture::KtxTex> texture) {
  if (finished_.exchange(true)) return;
  --open_;
  texture_ = std::move(texture);
  emit finished();  // Last: QML may delete this at once.
}

void ThumbResponse::finish(const QImage& image, const QString& error) {
  if (finished_.exchange(true)) return;
  --open_;
  image_ = image;
  error_ = error;
  emit finished();  // Last: QML may delete this at once.
}

QQuickImageResponse* ThumbProvider::requestImageResponse(
    const QString& id, const QSize& requested_size) {
  return service_->respond(service_, ThumbService::sourceOfId(id),
                           requested_size);
}

}  // namespace owl::media::thumbs

#include "moc_thumbservice.cpp"  // IWYU pragma: keep

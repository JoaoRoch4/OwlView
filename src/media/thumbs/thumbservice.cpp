// SPDX-License-Identifier: BSD-3-Clause

#include "thumbservice.h"

#include <webp/encode.h>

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
#include <QImageIOHandler>
#include <QImageReader>
#include <QMetaObject>
#include <QMutexLocker>
#include <QQuickTextureFactory>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimeZone>
#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <ranges>
#include <rfl/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "addresses.h"
#include "applogcalls.h"
#include "framegrabber.h"
#include "imagefetch.h"
#include "linkresolver.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "reduce/probe.hpp"
#include "statecodec.h"
#include "threadpriority.h"
#include "thumbpages.h"
#include "thumbprobe.h"

namespace owl::media::thumbs {

namespace {

constexpr auto kLevels = ThumbService::kLevels;
constexpr int kTop = ThumbService::kTop;
constexpr float kWebpQuality = 72;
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
 * Past this the oldest pages go, down to the second. Sized for plain BMP
 * pages (about 0.8 MB a 16:9 video, the three levels): some 1,200 videos;
 * WebP's (about 30 KB) never reach it.
 */
constexpr qint64 kPagesMaxBytes = static_cast<qint64>(1024) << 20;
constexpr qint64 kPagesKeepBytes = static_cast<qint64>(768) << 20;
constexpr int kChangedDelayMs = 200;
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
};
using SavedFacts = std::map<std::string, SavedFact>;

QString cacheRoot() {
  return QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
}

/**
 * v4 since 2026-10-24 (a video's page is its frame at 30%, and the smaller
 * pages shrank); facts.json stays in v3, whose facts still hold, and the
 * sweep removes v3's pages.
 */
QString pagesDir() { return cacheRoot() + QStringLiteral("/thumbs/v4"); }
QString oldPagesDir() { return cacheRoot() + QStringLiteral("/thumbs/v3"); }

/** A source's key: the SHA-1 of its URL. */
QString keyOf(const QUrl& source) {
  return QString::fromLatin1(
      QCryptographicHash::hash(source.toString(QUrl::FullyEncoded).toUtf8(),
                               QCryptographicHash::Sha1)
          .toHex());
}

/** A page's file: compressed WebP (webp) or plain BMP (thumbpages). */
QString pagePath(const QString& key, int level, bool webp) {
  return thumbpages::path(pagesDir(), key, level, webp);
}

/**
 * The page of key at level, in the format the option asks for (webp)
 * first, else in the other (kept side by side since 2026-11-28); empty
 * when there is none.
 */
QString pageOn(const QString& key, int level, bool webp) {
  return thumbpages::find(pagesDir(), key, level, webp);
}

bool isPageFile(const QString& name) {
  return name.endsWith(QStringLiteral(".bmp")) ||
         name.endsWith(QStringLiteral(".webp"));
}

/**
 * A request with no size gets the top page: 320, what it got until
 * 2026-10-25, stopped being a level on 2026-10-24.
 */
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

/**
 * Plain: the pixels as they are, behind BMP's header, which Android's
 * BitmapFactory reads too (the media notification's picture).
 */
QByteArray encodeBmp(const QImage& image) {
  QByteArray bytes;
  QBuffer buffer(&bytes);
  if (!buffer.open(QIODevice::WriteOnly) ||
      !image.convertToFormat(QImage::Format_RGB888).save(&buffer, "BMP")) {
    return {};
  }
  return bytes;
}

QByteArray encodeWebp(const QImage& image) {
  const QImage rgb = image.convertToFormat(QImage::Format_RGB888);
  uint8_t* out = nullptr;
  const size_t size =
      WebPEncodeRGB(rgb.constBits(), rgb.width(), rgb.height(),
                    static_cast<int>(rgb.bytesPerLine()), kWebpQuality, &out);
  QByteArray bytes(QByteArrayView(out, static_cast<qsizetype>(size)));
  WebPFree(out);
  return bytes;
}

QImage readPage(const QString& path) {
  if (path.isEmpty()) return QImage();
  if (!path.endsWith(QStringLiteral(".webp"))) {
    return QImage(path, "BMP");
  }
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return QImage();
  return owl::connection::web::imagefetch::decodeWebp(file.readAll());
}

/**
 * image as key's page at level, in the format asked for; the page in the
 * other format stays (AutorTodo, 2026-11-28: "as thumbs comprimidas e raw
 * devem ser preservadas, não uma substituir a outra").
 */
void keepPage(const QString& key, int level, const QImage& image, bool webp) {
  const QByteArray bytes = webp ? encodeWebp(image) : encodeBmp(image);
  thumbpages::write(pagePath(key, level, webp), bytes);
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
  QDir().mkpath(pagesDir());
  readers_.setMaxThreadCount(2);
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
                    saved.width,  saved.height,   saved.fps};
        if (facts.no_picture && facts.tried < kSoftFramesSince &&
            facts.width > 0 &&
            !vreduce::fits(facts.width, facts.height, facts.fps)) {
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
      {{Lane::kAll, "thumbs"}, {Lane::kNoDecoder, "thumbs-2"}}};
  for (std::size_t i = 0; i < kThreads.size(); ++i) {
    const Lane lane = kThreads[i].first;
    threads_[i] = QThread::create([this, lane] {
      owl::core::lowerThisThread();
      run(lane);
    });
    threads_[i]->setObjectName(QLatin1String(kThreads[i].second));
    threads_[i]->start();
  }
  watch_timer_.setInterval(5000);
  connect(&watch_timer_, &QTimer::timeout, this, &ThumbService::watch);
  watch_timer_.start();
  QTimer::singleShot(kSweepDelayMs, this,
                     [this] { readers_.start([this] { sweep(); }); });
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
  for (QThread* thread : threads_) {
    thread->wait();
    delete thread;
  }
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
    }
  }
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

QString ThumbService::picturePath(const QUrl& source) const {
  if (source.isEmpty()) return {};
  const QString key = keyOf(source);
  for (const int level : std::ranges::reverse_view(kLevels)) {
    QString path = pageOn(key, level, compress_);
    if (!path.isEmpty()) return path;
  }
  return {};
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
    if ((known.duration_ms >= 0 && (!video || known.width > 0)) ||
        known.no_picture || time - known.tried < kRetrySeconds ||
        probing_.contains(key)) {
      continue;
    }
    probing_.insert(key);
    probes_.push_back(source);
    added = true;
  }
  if (added) wake_.wakeOne();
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
  for (const int level : kLevels) {
    QFile::remove(pagePath(key, level, false));
    QFile::remove(pagePath(key, level, true));
  }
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
  const QString page = pageOn(key, response->level(), self->compress());
  {
    const QMutexLocker lock(&mutex_);
    used_.insert(key, now());
    const Facts known = facts_.value(key);
    if (known.no_picture && now() - known.tried < kRetrySeconds) {
      response->finish(QImage(), QStringLiteral("no picture"));
      return response;
    }
  }
  if (!page.isEmpty()) {  // On the disk: read by a reader thread.
    readers_.start([page, response] {
      const QImage image = readPage(page);
      response->finish(
          image, image.isNull() ? QStringLiteral("unreadable") : QString());
    });
    return response;
  }
  // A smaller page missing beside the top one (made before the levels
  // changed): scaled from it by a reader thread, the media left alone.
  const QString top_page = pageOn(key, kTop, self->compress());
  if (response->level() < kTop && !top_page.isEmpty()) {
    readers_.start([key, top_page, response, webp = compress_.load()] {
      const QImage image = fitted(readPage(top_page), response->level());
      if (!image.isNull()) keepPage(key, response->level(), image, webp);
      response->finish(
          image, image.isNull() ? QStringLiteral("unreadable") : QString());
    });
    return response;
  }
  // Made on the decoding thread, in order_'s order; a second request for the
  // same source joins the first, in its place.
  const QMutexLocker lock(&mutex_);
  if (const auto it = jobs_.constFind(key); it != jobs_.cend()) {
    (*it)->waiting.append(response);
    return response;
  }
  auto job = std::make_shared<Job>();
  job->source = source;
  job->key = key;
  job->waiting.append(response);
  jobs_.insert(key, std::move(job));
  order_.add(key);
  // Both: the one woken may be the lane that can't take it.
  wake_.wakeAll();
  return response;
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
  }
  // One being read or made finishes by itself.
  if (dropped) response->finish(QImage(), QStringLiteral("cancelled"));
}

bool ThumbService::hasWork(Lane lane) const {
  const auto free = [this](const QString& key) {
    return std::ranges::none_of(making_,
                                [&](const QString& made) { return made == key; });
  };
  if (lane == Lane::kNoDecoder) {
    return std::ranges::any_of(jobs_, [&](const std::shared_ptr<Job>& job) {
      return !needsDecoder(job->source) && free(job->key);
    });
  }
  if (borrowed_ > 0) return false;
  return !probes_.empty() ||
         std::ranges::any_of(jobs_, [&](const std::shared_ptr<Job>& job) {
           return free(job->key);
         });
}

std::shared_ptr<ThumbService::Job> ThumbService::takeJob(Lane lane) {
  // Never one the other lane is making: both would write its pages.
  const QString key = order_.takeIf([&](const QString& candidate) {
    if (std::ranges::any_of(making_, [&](const QString& made) {
          return made == candidate;
        })) {
      return false;
    }
    if (lane == Lane::kAll) return true;
    const auto job = jobs_.constFind(candidate);
    return job != jobs_.cend() && !needsDecoder((*job)->source);
  });
  return key.isEmpty() ? nullptr : jobs_.take(key);
}

void ThumbService::run(Lane lane) {
  const auto at = static_cast<std::size_t>(lane);
  for (;;) {
    std::shared_ptr<Job> job;
    QUrl probe;
    {
      QMutexLocker lock(&mutex_);
      while (!quit_ && !hasWork(lane)) wake_.wait(&mutex_);
      if (quit_) return;
      job = takeJob(lane);
      if (job) {
        making_[at] = job->key;
      } else {
        // Only kAll learns facts: a probe may open a video.
        probe = probes_.front();
        probes_.pop_front();
        probing_.remove(keyOf(probe));
        making_[at] = QStringLiteral("probe ") + keyOf(probe);
      }
      making_since_[at] = now() * 1000;
    }
    if (!job) {
      QElapsedTimer took;
      took.start();
      make(probe, keyOf(probe), true);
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
      }
      continue;
    }
    // Made by an earlier job meanwhile: read, not made again.
    const QString top_page = pageOn(job->key, kTop, compress_);
    QElapsedTimer took;
    took.start();
    const QImage top = !top_page.isEmpty() ? readPage(top_page)
                                           : make(job->source, job->key, false);
    if (took.elapsed() > 2000) {
      // The file's name too, never its folders or query (2026-12-16, the
      // user: "O app precisa de mais log"), and whether it made one.
      owl::core::applog::info(
          owl::core::applog::kMedia,
          "thumbs: picture of {}://{} {} took {} ms{}", job->source.scheme(),
          job->source.host(), job->source.fileName(),
          took.elapsed(), top.isNull() ? ", no picture" : "");
    }
    QList<ThumbResponse*> waiting;
    {
      const QMutexLocker lock(&mutex_);
      waiting = std::exchange(job->waiting, {});
    }
    for (ThumbResponse* response : std::as_const(waiting)) {
      response->finish(fitted(top, response->level()),
                       top.isNull() ? QStringLiteral("no picture") : QString());
    }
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
    if (making_[i].isEmpty()) continue;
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

QImage ThumbService::make(const QUrl& source, const QString& key, bool probe) {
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
    top = fitted(owl::connection::web::imagefetch::fetch(QUrl(remote)), kTop);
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
    }
    facts.duration_ms = 0;
    if (!probe) {
      // Decoded straight at the page's size (JPEG decodes at a fraction).
      if (size.isValid() && std::max(size.width(), size.height()) > kTop) {
        QSize scaled = size.scaled(kTop, kTop, Qt::KeepAspectRatio);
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
        top = grabber.frame(at, kTop);
        if (top.isNull()) top = fitted(grabber.coverArt(), kTop);
      }
    }
  }
  if (!top.isNull()) {
    if (facts.aspect <= 0) {
      facts.aspect = static_cast<double>(top.width()) / top.height();
    }
    const bool webp = compress_;
    for (const int level : kLevels) {
      keepPage(key, level, fitted(top, level), webp);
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
        known.width == facts.width && known.fps == facts.fps) {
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
  // Under the lock only copies, which Qt shares (a reference count each);
  // the picking and the strings come after, so the decoding thread waits no
  // more on up to kMaxFacts sorts and conversions (2026-10-25,
  // docs/otimizacoes-2026-10-25.md, item 5). Its next write then detaches
  // the hash it writes to, once per snapshot.
  QHash<QString, Facts> facts;
  QHash<QString, QString> remote;
  QHash<QString, qint64> used;
  {
    const QMutexLocker lock(&mutex_);
    facts = facts_;
    remote = remote_;
    used = used_;
  }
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
    state.emplace(key.toStdString(), std::move(saved));
  }
  return owl::core::writeState(std::move(state));
}

void ThumbService::sweep() {
  // The thumbnails from before this service (thumbnails/<sha1>.jpg, then
  // -640.jpg): made again here, as pages. The scene and seek previews' files
  // there stay. And v3's pages (before 2026-10-24), made again in v4 as
  // they are asked for.
  static const QRegularExpression kOld(
      QStringLiteral("^[0-9a-f]{40}(-640)?\\.jpg$"));
  int old = 0;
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
       QDirListing(oldPagesDir(), QDirListing::IteratorFlag::FilesOnly)) {
    if (entry.fileName().endsWith(QStringLiteral(".webp")) &&
        QFile::remove(entry.filePath())) {
      ++old;
    }
  }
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
}

QQuickTextureFactory* ThumbResponse::textureFactory() const {
  return QQuickTextureFactory::textureFactoryForImage(image_);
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

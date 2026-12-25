// SPDX-License-Identifier: BSD-3-Clause

#include "thumbcache.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <string>
#include <utility>

#include "addresses.h"
#include "applogcalls.h"
#include "mediaentry.h"
#include "notifications.h"
#include "owl/async/registry.h"

namespace owl::media::thumbs {

namespace {

constexpr int kTickMs = 500;
/** A long 4K video read on the CPU takes seconds; more is worth a line. */
constexpr std::chrono::seconds kSlowFile{60};

QList<QUrl> missing() {
  const ThumbService* thumbs = ThumbService::instance();
  return thumbs ? thumbs->withoutPage() : QList<QUrl>();
}

ThumbService::PageMade make(const QUrl& source) {
  ThumbService* thumbs = ThumbService::instance();
  return thumbs ? thumbs->makePage(source) : ThumbService::PageMade::kNoPicture;
}

}  // namespace

ThumbCache::ThumbCache(QObject* parent)
    : ThumbCache({.missing = &missing, .make = &make},
                 // One more than the cores: one may be waiting for the GPU.
                 QThread::idealThreadCount() + 1, parent) {}

ThumbCache::ThumbCache(Source source, int threads, QObject* parent)
    : QObject(parent),
      source_(source),
      threads_(std::max(threads, 1)),
      on_(static_cast<std::size_t>(threads_)),
      service_(OWL_JNI_CLASS("ThumbCacheService"), "cache notification") {
  tick_.setInterval(kTickMs);
  connect(&tick_, &QTimer::timeout, this, &ThumbCache::show);
}

ThumbCache::~ThumbCache() {
  stop_ = true;
  crew_.clear();
}

void ThumbCache::setStage(Stage stage) {
  if (stage == stage_) return;
  stage_ = stage;
  emit stageChanged();
}

double ThumbCache::leftMs() const {
  const int done = done_;
  // The first of each thread start together: a pace only after some rounds.
  if (stage_ != Making || done < 2 * threads_) return -1;
  return static_cast<double>(took_.elapsed()) / done * (total() - done);
}

QString ThumbCache::notificationText() const {
  if (stage_ != Making || files_.isEmpty()) return {};
  const QString count = tr("%1 of %2").arg(done_.load()).arg(total());
  // Not the last one taken of all: that may be done with a long video, taken
  // before it, still on.
  int on = 0;
  for (const std::atomic<int>& thread : on_) on = std::max(on, thread.load());
  if (on == 0) return count;
  return count + QStringLiteral(" · ") +
         owl::library::database::sources::nameOf(files_.at(on - 1));
}

void ThumbCache::start() {
  if (running()) return;
  crew_.clear();
  files_.clear();
  next_ = 0;
  done_ = 0;
  without_ = 0;
  stop_ = false;
  full_ = false;
  storage_spent_ = false;
  setStage(Looking);
  emit progressChanged();
  // Now, with the app on screen: Android starts no such service later.
  owl::android::notify::askForNotifications();
  show();
  auto look = owl::async::thread<QThread>::create("cache-look", [this] {
    const QList<QUrl> files = source_.missing();
    QMetaObject::invokeMethod(
        this, [this, files] { begin(files); }, Qt::QueuedConnection);
  });
  look->start();
  crew_.push_back(std::move(look));
}

void ThumbCache::begin(const QList<QUrl>& files) {
  crew_.clear();
  files_ = files;
  owl::core::applog::info(owl::core::applog::kMedia,
                          "thumb cache: {} files without a page, {} threads",
                          files_.size(), threads_);
  setStage(Making);
  took_.start();
  emit progressChanged();
  if (files_.isEmpty() || stop_) {
    finish();
    return;
  }
  working_ = threads_;
  for (int i = 1; std::atomic<int>& on : on_) {
    auto worker = owl::async::thread<QThread>::create(
        std::format("cache-{}", i++), [this, &on] { work(on); });
    worker->start();
    crew_.push_back(std::move(worker));
  }
  tick_.start();
}

void ThumbCache::work(std::atomic<int>& on) {
  while (!stop_ && !full_) {
    const int at = next_.fetch_add(1);
    if (at >= files_.size()) break;
    on = at + 1;
    const owl::async::Busy busy("make a page for the cache", kSlowFile);
    const auto made = source_.make(files_.at(at));
    if (made == ThumbService::PageMade::kFull ||
        made == ThumbService::PageMade::kNoStorage) {
      if (made == ThumbService::PageMade::kNoStorage) storage_spent_ = true;
      full_ = true;
      break;
    }
    if (made == ThumbService::PageMade::kNoPicture) ++without_;
    ++done_;
  }
  on = 0;
  if (working_.fetch_sub(1) == 1) {
    QMetaObject::invokeMethod(this, &ThumbCache::finish, Qt::QueuedConnection);
  }
}

void ThumbCache::finish() {
  tick_.stop();
  crew_.clear();
  service_.hide();
  const int done = done_;
  owl::core::applog::info(
      owl::core::applog::kMedia,
      "thumb cache: {} of {} files in {} ms, {} without a picture{}", done,
      total(), took_.elapsed(), without_.load(),
      storage_spent_ ? ", the storage is spent"
      : full_        ? ", the pages' limit is reached"
                     : "");
  setStage(full_ ? Full : done < total() ? Stopped : Finished);
  emit progressChanged();
}

void ThumbCache::stop() {
  if (running()) stop_ = true;
}

void ThumbCache::show() {
  emit progressChanged();
  const bool known = stage_ == Making && total() > 0;
  service_.show(tr("Creating the thumbnail cache"), notificationText(),
                known ? 100 * done_ / total() : -1);
}

}  // namespace owl::media::thumbs

#include "moc_thumbcache.cpp"  // IWYU pragma: keep

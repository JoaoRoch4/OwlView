// SPDX-License-Identifier: BSD-3-Clause

#include "knownposts.h"

#include <array>
#include <utility>

#include "applogcalls.h"
#include "mediadb.h"
#include "posttags.h"

namespace owl::connection::bridge {

namespace {

using Status = owl::jobs::DownloadManager::Status;

/** A download's status and what it alone answers. */
struct StatusAnswer {
  Status status;
  const char* answer;
};

/** Every status: in flight is queued, done saved, failed failed. */
constexpr auto kStatusAnswers = std::to_array<StatusAnswer>({
    {owl::jobs::DownloadManager::Queued, "queued"},
    {owl::jobs::DownloadManager::Running, "queued"},
    {owl::jobs::DownloadManager::Paused, "queued"},
    {owl::jobs::DownloadManager::Done, "saved"},
    {owl::jobs::DownloadManager::Failed, "failed"},
    {owl::jobs::DownloadManager::Cancelled, "none"},
});

}  // namespace

KnownPosts::KnownPosts(std::chrono::milliseconds fresh) : fresh_(fresh) {
  read();
}

KnownPosts::~KnownPosts() = default;

QString KnownPosts::answer(bool kept, std::optional<Status> status) {
  const char* by_status = "none";
  if (status) {
    const auto found =
        std::ranges::find(kStatusAnswers, *status, &StatusAnswer::status);
    if (found != kStatusAnswers.end()) by_status = found->answer;
  }
  const QString alone = QString::fromLatin1(by_status);
  // In flight says more than kept: it is being saved again.
  if (alone == QLatin1String("queued") || !kept) return alone;
  return QStringLiteral("saved");
}

QString KnownPosts::of(const QUrl& page, std::optional<Status> status,
                       const QString& md5) {
  bool kept = false;
  bool stale = false;
  {
    const owl::core::MutexLocker lock(&mutex_);
    kept = kept_.contains(owl::library::post::canonicalPost(page).toString(
               QUrl::FullyEncoded)) ||
           (!md5.isEmpty() && md5s_.contains(md5.toLower()));
    stale = !read_at_ || std::chrono::steady_clock::now() - *read_at_ >= fresh_;
  }
  if (stale) read();
  return answer(kept, status);
}

void KnownPosts::flush() { worker_.flush(); }

void KnownPosts::read() {
  {
    const owl::core::MutexLocker lock(&mutex_);
    if (reading_) return;
    reading_ = true;
  }
  worker_.post([this] {
    const owl::library::database::MediaDb* const db =
        owl::library::database::MediaDb::instance();
    // By the post's own address: one kept with the search it was opened
    // from (before 2026-12-22) is the same post.
    QSet<QString> kept;
    for (const QString& origin : db ? db->postOrigins() : QSet<QString>()) {
      kept.insert(
          owl::library::post::canonicalPost(QUrl(origin, QUrl::StrictMode))
              .toString(QUrl::FullyEncoded));
    }
    QSet<QString> md5s = db ? db->postMd5s() : QSet<QString>();
    owl::core::applog::debug(owl::core::applog::kBridge,
                             "known posts: {} kept, {} md5", kept.size(),
                             md5s.size());
    const owl::core::MutexLocker lock(&mutex_);
    kept_ = std::move(kept);
    md5s_ = std::move(md5s);
    read_at_ = std::chrono::steady_clock::now();
    reading_ = false;
  });
}

}  // namespace owl::connection::bridge

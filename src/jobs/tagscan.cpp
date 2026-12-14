// SPDX-License-Identifier: BSD-3-Clause

#include "tagscan.h"

#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QList>
#include <QString>
#include <QtLogging>
#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>

#include "addresses.h"
#include "applogcalls.h"
#include "boardlogins.h"
#include "mediadb.h"
#include "postimport.h"
#include "postname.h"
#include "posttags.h"
#include "tagapi.h"
#include "tagfile.h"

namespace owl::jobs {

namespace {

namespace board = owl::library::post;
namespace gallery = owl::connection::gallery;

TagScan* g_instance = nullptr;

/** Between two requests to the API: rule34 refuses bursts. */
constexpr std::chrono::milliseconds kRequestGap{1000};
/** What the scan knows of a file's post before asking the API. */
struct PostKey {
  QString id;
  QString md5;
  /** The id is only the name's digits: the post must be the file. */
  bool weak = false;
  /** The .json beside it already had the types: no request. */
  std::optional<board::PostInfo> post;
};

/** Whether tags have their types (any but general and rating). */
bool typed(const QList<board::PostTag>& tags) {
  return std::ranges::any_of(tags, [](const board::PostTag& tag) {
    return !tag.ns.isEmpty() && tag.ns != QLatin1String("rating");
  });
}

bool isRule34(const QString& site) {
  return site == QLatin1String("rule34") ||
         site == QLatin1String(OWL_RULE34_HOST);
}

/**
 * The post of the file at path, as far as it says: the .json gallery-dl
 * wrote beside it, the post the database keeps for it, the post it keeps
 * inside, then its name (postNamed(): an id or an md5 in it, the user's
 * request of 2026-12-14). Never the file's own md5:
 * the index also walks the camera's and the screenshots' folders, and the
 * user's photos would go to the site one by one. Empty when none names one.
 */
PostKey keyOf(const QString& path, const owl::library::database::MediaDb* db) {
  PostKey key;
  QFile json(path + QStringLiteral(".json"));
  if (json.open(QIODevice::ReadOnly)) {
    std::optional<board::PostInfo> info =
        board::postInfoFromJson(json.readAll(), QUrl());
    if (info && isRule34(info->site)) {
      key.id = info->id;
      key.md5 = info->md5;
      if (typed(info->tags) && !info->id.isEmpty()) {
        info->post = board::postUrlFor(info->site, info->id);
        key.post = std::move(info);
      }
      return key;
    }
  }
  if (db != nullptr) {
    if (const auto kept = db->postOfFile(path);
        kept && isRule34(kept->info.site) && !kept->info.id.isEmpty()) {
      key.id = kept->info.id;
      key.md5 = kept->info.md5;
      return key;
    }
  }
  if (const std::optional<board::PostInfo> kept = board::readTags(path);
      kept && isRule34(kept->site) && !kept->id.isEmpty()) {
    key.id = kept->id;
    key.md5 = kept->md5;
    return key;
  }
  const board::NamedPost named = board::postNamed(QFileInfo(path).fileName());
  key.id = named.id;
  key.md5 = named.md5;
  key.weak = named.weak;
  return key;
}

/** Waits out the gap between requests; false once told to stop. */
bool waitGap(const std::atomic_bool& stop) {
  constexpr std::chrono::milliseconds kStep{100};
  for (std::chrono::milliseconds waited{0}; waited < kRequestGap;
       waited += kStep) {
    if (stop.load()) return false;
    QThread::sleep(kStep);
  }
  return !stop.load();
}

}  // namespace

TagScan::TagScan(QObject* parent) : QObject(parent) {
  g_instance = this;
  if (gallery::BoardLogins* logins = gallery::BoardLogins::instance()) {
    connect(logins, &gallery::BoardLogins::changed, this, &TagScan::changed);
  }
}

TagScan::~TagScan() {
  if (worker_) {
    stop_->store(true);
    worker_->wait();
  }
  if (g_instance == this) g_instance = nullptr;
}

TagScan* TagScan::instance() { return g_instance; }

TagScan* TagScan::create(QQmlEngine* /*engine*/, QJSEngine* /*script_engine*/) {
  Q_ASSERT(g_instance);
  QJSEngine::setObjectOwnership(g_instance, QJSEngine::CppOwnership);
  return g_instance;
}

void TagScan::setSource(Source source) { source_ = std::move(source); }

bool TagScan::hasKey() const {
  const gallery::BoardLogins* logins = gallery::BoardLogins::instance();
  return logins != nullptr &&
         logins->hasApiKey(QStringLiteral(OWL_RULE34_HOST));
}

void TagScan::start() {
  if (running_ || !hasKey()) return;
  const QStringList files = source_ ? source_() : QStringList();
  const gallery::BoardLogin login = gallery::BoardLogins::instance()->loginFor(
      QStringLiteral(OWL_RULE34_HOST));
  running_ = true;
  total_ = static_cast<int>(files.size());
  checked_ = 0;
  tagged_ = 0;
  stop_ = std::make_shared<std::atomic_bool>(false);
  owl::core::applog::info(owl::core::applog::kJobs, "tag scan: {} files",
                          total_);
  // The worker reports to this object, on its thread; the destructor waits
  // for it, so this is alive while it runs.
  worker_.reset(QThread::create([this, files, login, stop = stop_] {
    owl::library::database::MediaDb* const db =
        owl::library::database::MediaDb::instance();
    int checked = 0;
    int tagged = 0;
    bool asked = false;
    for (const QString& path : files) {
      if (stop->load()) break;
      ++checked;
      const bool has_types =
          db != nullptr && typed(db->tagsOf({path}).value(path));
      if (!has_types) {
        PostKey key = keyOf(path, db);
        std::optional<board::PostInfo> post = std::move(key.post);
        if (!post && (!key.id.isEmpty() || !key.md5.isEmpty())) {
          if (asked && !waitGap(*stop)) break;
          asked = true;
          post = gallery::tagapi::lookUp(
                     key.id, key.id.isEmpty() ? key.md5 : QString(), login)
                     .post;
          // A name of digits alone could be any app's: the post counts
          // only when its md5 is the file's, worked out here.
          if (post && key.weak && !board::isPostFile(path, post->md5)) {
            owl::core::applog::debug(owl::core::applog::kJobs,
                                     "tag scan: {} isn't post {}",
                                     QFileInfo(path).fileName(), key.id);
            post.reset();
          }
        }
        if (post) {
          const board::Import imported =
              board::importPost({path}, *post, {}, {}, db, /*move=*/false,
                                /*writeTags=*/true, board::TagWrite::kSafe);
          if (!imported.files.isEmpty()) ++tagged;
        }
      }
      QMetaObject::invokeMethod(
          this, [this, checked, tagged] { report(checked, tagged); },
          Qt::QueuedConnection);
    }
  }));
  connect(worker_.get(), &QThread::finished, this, &TagScan::finished);
  worker_->start(QThread::LowPriority);
  emit changed();
}

void TagScan::stop() {
  if (stop_) stop_->store(true);
}

void TagScan::report(int checked, int tagged) {
  checked_ = checked;
  tagged_ = tagged;
  emit changed();
}

void TagScan::finished() {
  // The last reports were queued before the thread ended: let them in.
  QMetaObject::invokeMethod(
      this,
      [this] {
        running_ = false;
        owl::core::applog::info(owl::core::applog::kJobs,
                                "tag scan: {} of {} checked, {} tagged",
                                checked_, total_, tagged_);
        emit changed();
      },
      Qt::QueuedConnection);
}

}  // namespace owl::jobs

#include "moc_tagscan.cpp"  // IWYU pragma: keep

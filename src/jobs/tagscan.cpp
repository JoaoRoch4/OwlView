// SPDX-License-Identifier: BSD-3-Clause

#include "tagscan.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QtLogging>
#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>

#include "addresses.h"
#include "boardlogins.h"
#include "mediadb.h"
#include "mediakind.h"
#include "postimport.h"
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
/** The largest file whose own md5 is worked out (a picture's, a GIF's). */
constexpr qint64 kHashLimit = qint64{64} * 1024 * 1024;

/** What the scan knows of a file's post before asking the API. */
struct PostKey {
  QString id;
  QString md5;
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

/** The md5 of the file at path, for a picture or a GIF small enough. */
QString md5Of(const QString& path) {
  const QFileInfo info(path);
  if (info.size() > kHashLimit) return {};
  const owl::media::formats::MediaKind kind =
      owl::media::formats::mediaKindOf(info.fileName());
  if (kind != owl::media::formats::MediaKind::kImage) return {};
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {};
  QCryptographicHash hash(QCryptographicHash::Md5);
  if (!hash.addData(&file)) return {};
  return QString::fromLatin1(hash.result().toHex());
}

/**
 * The post of the file at path, as far as it says: the .json gallery-dl
 * wrote beside it, the post it keeps inside, gallery-dl's name, an md5 in
 * the name, the file's own md5. Empty when none of them names one.
 */
PostKey keyOf(const QString& path) {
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
  if (const std::optional<board::PostInfo> kept = board::readTags(path);
      kept && isRule34(kept->site) && !kept->id.isEmpty()) {
    key.id = kept->id;
    key.md5 = kept->md5;
    return key;
  }
  static const QRegularExpression kGalleryName(
      QStringLiteral("^rule34_(\\d+)_([0-9a-f]{32})"),
      QRegularExpression::CaseInsensitiveOption);
  static const QRegularExpression kMd5(
      QStringLiteral("(?:^|[^0-9a-f])([0-9a-f]{32})(?:[^0-9a-f]|$)"),
      QRegularExpression::CaseInsensitiveOption);
  const QString name = QFileInfo(path).fileName();
  if (const QRegularExpressionMatch match = kGalleryName.match(name);
      match.hasMatch()) {
    key.id = match.captured(1);
    key.md5 = match.captured(2).toLower();
    return key;
  }
  if (const QRegularExpressionMatch match = kMd5.match(name);
      match.hasMatch()) {
    key.md5 = match.captured(1).toLower();
    return key;
  }
  key.md5 = md5Of(path);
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
  qInfo("tag scan: %d files", total_);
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
        PostKey key = keyOf(path);
        std::optional<board::PostInfo> post = std::move(key.post);
        if (!post && (!key.id.isEmpty() || !key.md5.isEmpty())) {
          if (asked && !waitGap(*stop)) break;
          asked = true;
          post = gallery::tagapi::lookUp(
                     key.id, key.id.isEmpty() ? key.md5 : QString(), login)
                     .post;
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
        qInfo("tag scan: %d of %d checked, %d tagged", checked_, total_,
              tagged_);
        emit changed();
      },
      Qt::QueuedConnection);
}

}  // namespace owl::jobs

#include "moc_tagscan.cpp"  // IWYU pragma: keep

// SPDX-License-Identifier: BSD-3-Clause

#include "tagscan.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QList>
#include <QSettings>
#include <QString>
#include <QtLogging>
#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>

#include "applogcalls.h"
#include "boardlogins.h"
#include "entryorder.h"
#include "filebrowser.h"
#include "folderpicker.h"
#include "mediadb.h"
#include "mediaindex.h"
#include "postimport.h"
#include "postname.h"
#include "posttags.h"
#include "tagapi.h"
#include "tagfile.h"
#include "tagwalk.h"
#include "treepath.h"
#include "webaddresses.h"

namespace owl::jobs {

namespace {

namespace board = owl::library::post;
namespace gallery = owl::connection::gallery;

TagScan* g_instance = nullptr;

/** scanFolder()'s folder, in the app's settings. */
constexpr char kFolderKey[] = "tagScan/folder";
/** The files a folder's walk keeps for the search, per transaction. */
constexpr qsizetype kKeepBatch = 200;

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

namespace {

/**
 * Keeps the files a folder's walk found (their facts, name and kind), so
 * the search and the tags window find them below the index's depth too.
 */
void keepFiles(owl::library::database::MediaDb* db, const QStringList& files) {
  using owl::library::database::MediaDb;
  QList<MediaDb::KeptFile> kept;
  const auto flush = [db, &kept] {
    db->putFiles(kept);
    kept.clear();
  };
  for (const QString& path : files) {
    const QFileInfo info(path);
    owl::library::FileFacts facts;
    facts.size = info.size();
    facts.modified = info.lastModified().toMSecsSinceEpoch();
    facts.folder = info.absolutePath();
    kept.append(
        {path, facts, info.fileName(), MediaDb::kindOf(info.fileName())});
    if (kept.size() >= kKeepBatch) flush();
  }
  if (!kept.isEmpty()) flush();
}

/**
 * Reads the tags inside the file at path once per version of it (its
 * modified against tagsReadAt()) into db; whether they have types.
 */
bool readInside(owl::library::database::MediaDb* db, TagScan::TagReader reader,
                const QString& path) {
  const QFileInfo info(path);
  if (!info.isFile()) return false;  // Gone since the walk.
  const qint64 modified = info.lastModified().toMSecsSinceEpoch();
  if (db->tagsReadAt(path) == modified) return false;
  const QList<board::PostTag> inside = reader(path);
  // A failed write is said in the log; the next run reads it again.
  static_cast<void>(db->putFileTags(path, modified, inside));
  return typed(inside);
}

}  // namespace

TagScan::TagScan(QObject* parent)
    : QObject(parent),
      folder_(QSettings().value(QLatin1String(kFolderKey)).toString()) {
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

QString TagScan::folderName() const {
  return folder_.isEmpty() ? QString() : QFileInfo(folder_).fileName();
}

void TagScan::setFolder(const QString& path) {
  if (folder_ == path) return;
  folder_ = path;
  QSettings settings;
  if (path.isEmpty()) {
    settings.remove(QLatin1String(kFolderKey));
  } else {
    settings.setValue(QLatin1String(kFolderKey), path);
  }
  emit changed();
}

bool TagScan::setFolderFromTree(const QString& tree_uri) {
  const std::optional<QString> path = owl::storage::treeUriPath(
      tree_uri, owl::storage::FileBrowser::storagePath());
  if (!path) {
    owl::core::applog::info(owl::core::applog::kJobs,
                            "tag scan: folder refused: {}", tree_uri);
    emit folderRefused();
    return false;
  }
  owl::core::applog::info(owl::core::applog::kJobs, "tag scan: folder: {}",
                          *path);
  setFolder(*path);
  return true;
}

void TagScan::chooseFolder() {
  owl::storage::folderpicker::pick(
      this, owl::storage::folderpicker::kTagScanFolder,
      [](QObject* target, int /*purpose*/, const QString& tree) {
        static_cast<void>(
            static_cast<TagScan*>(target)->setFolderFromTree(tree));
      });
}

void TagScan::start() {
  if (running_ || !hasKey()) return;
  launch(QString(), source_ ? source_() : QStringList());
}

void TagScan::scanFolder() {
  if (running_) return;
  launch(folder_.isEmpty() ? owl::storage::FileBrowser::storagePath() : folder_,
         {});
}

void TagScan::launch(const QString& root, const QStringList& files) {
  std::optional<gallery::BoardLogin> login;
  if (hasKey()) {
    login = gallery::BoardLogins::instance()->loginFor(
        QStringLiteral(OWL_RULE34_HOST));
  }
  running_ = true;
  total_ = static_cast<int>(files.size());
  checked_ = 0;
  tagged_ = 0;
  stop_ = std::make_shared<std::atomic_bool>(false);
  if (root.isEmpty()) {
    owl::core::applog::info(owl::core::applog::kJobs, "tag scan: {} files",
                            total_);
  } else {
    owl::core::applog::info(owl::core::applog::kJobs, "tag scan: walking {}{}",
                            root,
                            login ? "" : " (no key: tags inside files only)");
  }
  // The worker reports to this object, on its thread; the destructor waits
  // for it, so this is alive while it runs.
  worker_ = owl::async::thread<QThread>::create(
      "tag scan", [this, root, files, login, reader = reader_, stop = stop_] {
        owl::library::database::MediaDb* const db =
            owl::library::database::MediaDb::instance();
        QStringList todo = files;
        if (!root.isEmpty()) {
          todo = tagwalk::mediaUnder(root, *stop);
          if (db != nullptr && !stop->load()) keepFiles(db, todo);
          QMetaObject::invokeMethod(
              this,
              [this, total = static_cast<int>(todo.size())] {
                setTotal(total);
              },
              Qt::QueuedConnection);
        }
        int checked = 0;
        int tagged = 0;
        bool asked = false;
        for (const QString& path : std::as_const(todo)) {
          if (stop->load()) break;
          ++checked;
          // One file at a time: the API's waits included.
          const owl::async::Busy busy("scan a file's tags",
                                      std::chrono::seconds(60));
          bool has_types =
              db != nullptr && typed(db->tagsOf({path}).value(path));
          if (!has_types && db != nullptr && reader != nullptr &&
              readInside(db, reader, path)) {
            has_types = true;
            ++tagged;
          }
          if (!has_types && login) {
            PostKey key = keyOf(path, db);
            std::optional<board::PostInfo> post = std::move(key.post);
            if (!post && (!key.id.isEmpty() || !key.md5.isEmpty())) {
              if (asked && !waitGap(*stop)) break;
              asked = true;
              post = gallery::tagapi::lookUp(
                         key.id, key.id.isEmpty() ? key.md5 : QString(), *login)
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
      });
  connect(worker_.get(), &QThread::finished, this, &TagScan::finished);
  worker_->start(QThread::LowPriority);
  emit changed();
}

void TagScan::setIndex(owl::library::database::MediaIndex* index) {
  index_ = index;
}

void TagScan::redoAll() { redo(Redo::kNewDatabase); }

void TagScan::refile() { redo(Redo::kForgetFiles); }

void TagScan::redo(Redo how) {
  if (running_) {
    // The scan under way ends first; finished() goes on with the redo.
    redo_pending_ = how;
    stop_->store(true);  // Not stop(): it drops a pending redo.
    return;
  }
  resetDatabase(how);
}

void TagScan::resetDatabase(Redo how) {
  running_ = true;
  total_ = 0;
  checked_ = 0;
  tagged_ = 0;
  stop_ = std::make_shared<std::atomic_bool>(false);
  owl::core::applog::info(
      owl::core::applog::kJobs, "tag scan: {}",
      how == Redo::kNewDatabase ? "redo all" : "the files again");
  // Never on the GUI thread: reset() closes and opens the file, and waits
  // for the database's writer.
  worker_ = owl::async::thread<QThread>::create("tags redo", [how] {
    owl::library::database::MediaDb* const db =
        owl::library::database::MediaDb::instance();
    if (how == Redo::kForgetFiles) {
      const bool forgot = db != nullptr && db->forgetFiles();
      owl::core::applog::info(owl::core::applog::kJobs,
                              "tag scan: the files {}",
                              forgot ? "forgotten" : "could not be forgotten");
      return;
    }
    const bool kept = db != nullptr && db->reset();
    owl::core::applog::info(owl::core::applog::kJobs, "tag scan: redo all, {}",
                            kept ? "old database kept as media.db.bak"
                                 : "the database was not made again");
  });
  connect(worker_.get(), &QThread::finished, this, &TagScan::afterReset);
  worker_->start(QThread::LowPriority);
  emit changed();
}

void TagScan::afterReset() {
  if (stop_->load()) {
    endWithoutScan();
    return;
  }
  if (index_ == nullptr) {
    scanAfterRedo();
    return;
  }
  // The index's next walk (its changed()) fills the new database's files;
  // the folder's scan after it, once.
  index_wait_ =
      connect(index_, &owl::library::database::MediaIndex::changed, this,
              &TagScan::scanAfterRedo, Qt::SingleShotConnection);
  index_->rescan();
}

void TagScan::scanAfterRedo() {
  index_wait_ = {};
  if (stop_->load()) {
    endWithoutScan();
    return;
  }
  // scanFolder() starts only when nothing runs; running_ is set again in
  // the same call, so the screen never sees it off.
  running_ = false;
  scanFolder();
}

void TagScan::endWithoutScan() {
  running_ = false;
  owl::core::applog::info(owl::core::applog::kJobs,
                          "tag scan: redo all stopped before the scan");
  emit changed();
  emit scanEnded();
}

void TagScan::stop() {
  redo_pending_.reset();
  if (stop_) stop_->store(true);
  // Waiting for the index's walk: over now, not when the walk is.
  if (index_wait_) {
    disconnect(index_wait_);
    index_wait_ = {};
    endWithoutScan();
  }
}

void TagScan::setTotal(int total) {
  total_ = total;
  emit changed();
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
        owl::core::applog::info(owl::core::applog::kJobs,
                                "tag scan: {} of {} checked, {} tagged",
                                checked_, total_, tagged_);
        if (const auto how = std::exchange(redo_pending_, std::nullopt)) {
          // redo() stopped this run: the redo goes on, one run to the
          // screen and one scanEnded() at its end.
          resetDatabase(*how);
          return;
        }
        running_ = false;
        emit changed();
        emit scanEnded();
      },
      Qt::QueuedConnection);
}

}  // namespace owl::jobs

#include "moc_tagscan.cpp"  // IWYU pragma: keep

// SPDX-License-Identifier: BSD-3-Clause

#include "downloadmanager.h"

#include <owl/async/process.h>
#include <owl/external/qt/async/async.h>

#include <QAnyStringView>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QMetaObject>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <exception>
#include <expected>
#include <ranges>
#include <rfl/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "applogcalls.h"
#include "boardlogins.h"
#include "enumor.h"
#include "filebrowser.h"
#include "filefetch.h"
#include "folderpicker.h"
#include "gallerydl.h"
#include "linkname.h"
#include "listpages.h"
#include "mediadb.h"
#include "mediakind.h"
#include "notifications.h"
#include "pathaddresses.h"
#include "postimport.h"
#include "posttags.h"
#include "statecodec.h"
#include "tagapi.h"
#include "threadpriority.h"
#include "treepath.h"
#include "webaddresses.h"
#include "ytdlp.h"
#include "ytdlpattempts.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace owl::jobs {

namespace {

/**
 * What the user gave the app for site's board (BoardLogins): site is
 * gallery-dl's category (rule34) or the script's host (rule34.xxx). None
 * when the app keeps no logins.
 */
owl::connection::gallery::BoardLogin boardLoginFor(const QString& site) {
  const owl::connection::gallery::BoardLogins* logins =
      owl::connection::gallery::BoardLogins::instance();
  if (logins == nullptr) return {};
  return logins->loginFor(
      site == QLatin1String("rule34") ? QStringLiteral(OWL_RULE34_HOST) : site);
}

/** Whether site is rule34's, whose API gives the tags' types (tagapi.h). */
bool isRule34(const QString& site) {
  return site == QLatin1String("rule34") ||
         site == QLatin1String(OWL_RULE34_HOST);
}

/** downloads.json (reflect-cpp): the list, newest first. */
struct SavedDownload {
  std::string page;
  std::string title;
  int status = 0;  /**< DownloadManager::Status. */
  int quality = 0; /**< DownloadManager::Quality. */
  std::string detail;
  std::string file;    /**< The saved file's path, once done. */
  bool reduce = false; /**< Converted once saved (downloadAndReduce). */
  std::string referer; /**< Sent as Referer (queue(): Image Board Helper). */
  bool named = false;  /**< The title was given, and stays. */
  std::string work;    /**< Its work folder's key (the part downloaded). */
  /**
   * An image board's post (Entry::post): its page, empty without one, and
   * what the script said of it, the tags as "ns:name" (PostTag::text()).
   * Flat: reflect-cpp can't read a struct without linkage as a field.
   */
  std::string post;
  std::string post_site;
  std::string post_id;
  std::string post_source;
  std::string post_file;
  std::string post_md5;
  std::vector<std::string> post_tags;
};

/**
 * The file's name in the folder is ytdlp::outputTemplate()'s: a direct file's
 * own name, else the title, cut to 150 bytes, and the video's id, so two
 * videos of the same name don't clash.
 * Progress at most this often, besides each new percent.
 */
constexpr qint64 kPostIntervalMs = 500;

/** A run's, unique among the runs of the app (each run a number of its own). */
/**
 * A run's number, never given twice while the app lives, whatever manager
 * asks: yt-dlp's and gallery-dl's runs are stopped by it, and one stopped as
 * it ended would stop the next to have its number (the tests' second manager
 * lost a download so, 2026-12-24).
 */
int newRun() {
  static std::atomic<int> last = 0;
  return ++last;
}

QString processId(int run) { return QStringLiteral("download-%1").arg(run); }

/** A post's tags as downloads.json keeps them, "ns:name". */
std::vector<std::string> tagTexts(
    const QList<owl::library::post::PostTag>& tags) {
  std::vector<std::string> texts;
  texts.reserve(static_cast<size_t>(tags.size()));
  for (const owl::library::post::PostTag& tag : tags) {
    texts.push_back(tag.text().toStdString());
  }
  return texts;
}

/** A new work folder's key. */
QString newWork() { return QUuid::createUuid().toString(QUuid::Id128); }

bool isWebLink(const QUrl& link) {
  return link.isValid() && !link.host().isEmpty() &&
         (link.scheme() == QLatin1String("http") ||
          link.scheme() == QLatin1String("https"));
}

/**
 * yt-dlp's format for a quality: the best video up to that height in H.264
 * with AAC audio (what the phone decodes in hardware, and what an MP4 holds
 * best), else any codec up to it, else one file with both, else anything.
 * The audio alone: M4A (AAC) first.
 */
QString formatFor(DownloadManager::Quality quality) {
  if (quality == DownloadManager::AudioOnly) {
    return QStringLiteral("ba[ext=m4a]/ba/b");
  }
  const int height = quality == DownloadManager::Up1080  ? 1080
                     : quality == DownloadManager::Up720 ? 720
                                                         : 480;
  return QStringLiteral(
             "bv*[height<=%1][vcodec^=avc1]+ba[ext=m4a]/bv*[height<=%1]+ba/"
             "b[height<=%1]/b")
      .arg(height);
}

#ifdef Q_OS_ANDROID

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

#endif

/**
 * Where downloads of a kind go until a folder is chosen: the storage's
 * Movies and Pictures, as Android's own apps keep them.
 */
QString defaultFolder(DownloadManager::FolderKind kind) {
  return owl::storage::FileBrowser::storagePath() +
         (kind == DownloadManager::Videos ? QLatin1String(OWL_MOVIES_FOLDER)
                                          : QLatin1String(OWL_PICTURES_FOLDER));
}

/** Each folder's key in the "downloads" group of the settings. */
QAnyStringView folderKey(DownloadManager::FolderKind kind) {
  return kind == DownloadManager::Videos ? "videoFolder" : "pictureFolder";
}

/**
 * Where the downloads' work folders go: kept (not the cache, which Android
 * empties when space runs short, and a paused download would start over),
 * and on Android out of its automatic backup (getNoBackupFilesDir: the
 * manifest doesn't turn the backup off, and a big part file would overrun
 * its 25 MB and take the playlists' backup with it).
 */
QString workRoot() {
#ifdef Q_OS_ANDROID
  const QJniObject dir =
      context().callObjectMethod("getNoBackupFilesDir", "()Ljava/io/File;");
  if (dir.isValid()) {
    return dir.callObjectMethod("getAbsolutePath", "()Ljava/lang/String;")
        .toString();
  }
#endif
  return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
}

/**
 * What the user calls a file yt-dlp writes ("Title [id].f18.mp4"): its title.
 */
QString titleOf(const QString& path) {
  static const QRegularExpression kFormatId(QStringLiteral(R"(\.f[\w-]+$)"));
  static const QRegularExpression kVideoId(QStringLiteral(R"(\s\[[^\]]+\]$)"));
  QString name = QFileInfo(path).completeBaseName();
  name.remove(kFormatId);
  name.remove(kVideoId);
  return name;
}

/**
 * The size, speed and time left in a progress line of yt-dlp's
 * ("[download]  12.3% of ~  45.67MiB at  1.23MiB/s ETA 00:30"), worded.
 */
QString progressText(int percent, const QString& size, const QString& speed,
                     const QString& eta) {
  const auto known = [](const QString& value) {
    return !value.isEmpty() && !value.startsWith(QLatin1String("Unknown"));
  };
  QStringList parts{
      known(size) ? DownloadManager::tr("%1% of %2").arg(percent).arg(size)
                  : QStringLiteral("%1%").arg(percent)};
  if (known(speed)) parts.append(speed);
  // yt-dlp says "00:44"; the design "0:44".
  QString left = eta;
  if (left.size() > 4 && left.startsWith(QLatin1Char('0')) &&
      left.at(1).isDigit()) {
    left.remove(0, 1);
  }
  if (known(eta)) parts.append(DownloadManager::tr("%1 left").arg(left));
  return parts.join(QStringLiteral(" · "));
}

}  // namespace

DownloadManager::DownloadManager(QObject* parent)
    : QAbstractListModel(parent), list_file_(QStringLiteral("downloads.json")) {
  settings_.beginGroup("downloads");
  quality_ =
      owl::core::enumOr(settings_.value("quality", Up1080).toInt(), Up1080);
  for (const FolderKind kind : {Videos, Pictures}) {
    folders_[kind] = settings_.value(folderKey(kind)).toString();
  }
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    connect(thumbs, &owl::media::thumbs::ThumbService::factsChanged, this,
            &DownloadManager::factsChanged);
  }
  max_running_ =
      std::clamp(settings_.value("maxRunning", kDefaultRunning).toInt(),
                 kMinRunning, kMaxChoice);
  load();
  // Nice 10, and yt-dlp's process and threads, which it starts, with them:
  // kThreadsPerStage of each stage, of which mayTake() lets kMaxIdentifying
  // read posts and maxRunning download.
  for (const Stage stage : {Stage::kIdentify, Stage::kDownload}) {
    for (int i = 0; i < kThreadsPerStage; ++i) {
      auto thread = owl::async::thread<QThread>::create(
          stage == Stage::kIdentify ? "identify" : "download",
          [this, stage, first = stage == Stage::kIdentify && i == 0] {
            owl::core::lowerThisThread();
            // Before any job: a gallery-dl run of this start must not lose
            // its folder to the clean-up.
            if (first) dropGalleryLeftovers();
            run(stage);
          });
      thread->start();
      threads_.push_back(std::move(thread));
    }
  }
  // Those left unfinished last time go on: the service, once the window is up.
  QTimer::singleShot(0, this, &DownloadManager::updateService);
}

DownloadManager::~DownloadManager() {
  QSet<int> running;
  {
    const QMutexLocker lock(&mutex_);
    quit_ = true;
    queue_.clear();
    running = running_;
    // As paused: their work stays, and the next run of the app goes on.
    paused_.unite(running);
  }
  // Or closing the app would wait for the downloads to end.
  for (const int id : std::as_const(running)) stopProcess(id);
  if (list_run_ > 0) {
    owl::connection::web::ytdlp::cancel(processId(list_run_));
  }
  wake_.wakeAll();
  threads_.clear();
}

int DownloadManager::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(entries_.size());
}

QVariant DownloadManager::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return QVariant();
  const Entry& entry = entries_.at(index.row());
  switch (role) {
    case Qt::DisplayRole:
    case kTitleRole:
      return entry.title;
    case kStatusRole:
      return static_cast<int>(entry.status);
    case kProgressRole:
      return entry.progress;
    case kDetailRole:
      return entry.detail;
    case kFileRole:
      return entry.file;
    case kThumbnailRole:
      // ThumbService's: the saved file's, or until then the page's picture
      // (yt-dlp named it when the link played).
      return owl::media::thumbs::ThumbService::imageUrl(pictureOf(entry));
    case kAspectRole:
      return factsOf(entry).aspect;
    case kDurationRole:
      return factsOf(entry).duration_ms;
    case kExtRole:
      if (!entry.file.isEmpty()) {
        return QFileInfo(entry.file.toLocalFile()).suffix().toLower();
      }
      if (entry.engine == Engine::kCurl) {
        return QFileInfo(owl::connection::link::linkFileName(entry.page))
            .suffix()
            .toLower();
      }
      return entry.quality == AudioOnly ? QStringLiteral("m4a")
                                        : QStringLiteral("mp4");
    default:
      return QVariant();
  }
}

QUrl DownloadManager::pictureOf(const Entry& entry) {
  return entry.status == Done && !entry.file.isEmpty() ? entry.file
                                                       : entry.page;
}

owl::media::thumbs::ThumbService::Facts DownloadManager::factsOf(
    const Entry& entry) {
  owl::media::thumbs::ThumbService* thumbs =
      owl::media::thumbs::ThumbService::instance();
  return thumbs ? thumbs->facts(pictureOf(entry))
                : owl::media::thumbs::ThumbService::Facts();
}

void DownloadManager::factsChanged(const QList<QUrl>& sources) {
  const QSet<QUrl> changed(sources.cbegin(), sources.cend());
  for (int row = 0; row < entries_.size(); ++row) {
    if (!changed.contains(pictureOf(entries_.at(row)))) continue;
    // A page's picture may have just been named (setRemoteImage).
    emit dataChanged(index(row), index(row),
                     {kAspectRole, kDurationRole, kThumbnailRole});
  }
}

QHash<int, QByteArray> DownloadManager::roleNames() const {
  return {{kTitleRole, "title"},
          {kStatusRole, "status"},
          {kProgressRole, "progress"},
          {kDetailRole, "detail"},
          {kFileRole, "file"},
          {kThumbnailRole, "thumbnail"},
          {kAspectRole, "aspect"},
          {kDurationRole, "duration"},
          {kExtRole, "ext"}};
}

QString DownloadManager::folderOf(FolderKind kind) const {
  return destinationOf(kind).path;
}

DownloadManager::Destination DownloadManager::destinationOf(
    FolderKind kind) const {
  // The download thread reads it too.
  const QMutexLocker lock(&mutex_);
  const QString& chosen = folders_[kind];
  return chosen.isEmpty() ? Destination{defaultFolder(kind), false}
                          : Destination{chosen, true};
}

void DownloadManager::setFolder(FolderKind kind, const QString& path) {
  {
    const QMutexLocker lock(&mutex_);
    if (folders_[kind] == path) return;
    folders_[kind] = path;
  }
  if (path.isEmpty()) {
    settings_.remove(folderKey(kind));
  } else {
    settings_.setValue(folderKey(kind), path);
  }
  emit foldersChanged();
}

void DownloadManager::chooseFolder(DownloadManager::FolderKind kind) {
  emit folderChoiceAsked(kind);
  owl::storage::folderpicker::pick(
      this, kind, [](QObject* target, int purpose, const QString& tree) {
        static_cast<void>(
            static_cast<DownloadManager*>(target)->setFolderFromTree(
                static_cast<FolderKind>(purpose), tree));
      });
}

bool DownloadManager::setFolderFromTree(FolderKind kind,
                                        const QString& tree_uri) {
  const std::optional<QString> path = owl::storage::treeUriPath(
      tree_uri, owl::storage::FileBrowser::storagePath());
  if (!path) {
    // What the picker gave, to see why (an SD card, a provider's shortcut).
    owl::core::applog::info(owl::core::applog::kJobs,
                            "downloads: folder refused: {}", tree_uri);
    emit folderRefused();
    return false;
  }
  owl::core::applog::info(owl::core::applog::kJobs, "downloads: {} folder: {}",
                          kind == Videos ? "videos" : "pictures", *path);
  setFolder(kind, *path);
  return true;
}

QString DownloadManager::videoFolderName() const {
  return QFileInfo(videoFolder()).fileName();
}

QString DownloadManager::pictureFolderName() const {
  return QFileInfo(pictureFolder()).fileName();
}

int DownloadManager::active() const {
  return static_cast<int>(
      std::count_if(entries_.cbegin(), entries_.cend(), [](const Entry& entry) {
        return entry.status == Queued || entry.status == Running;
      }));
}

bool DownloadManager::hasFinished() const {
  return std::any_of(entries_.cbegin(), entries_.cend(), [](const Entry& e) {
    return e.status == Done || e.status == Failed || e.status == Cancelled;
  });
}

void DownloadManager::setQuality(Quality quality) {
  if (quality == quality_) return;
  quality_ = quality;
  settings_.setValue("quality", static_cast<int>(quality_));
  emit qualityChanged();
}

int DownloadManager::paused() const {
  return static_cast<int>(
      std::count_if(entries_.cbegin(), entries_.cend(),
                    [](const Entry& entry) { return entry.status == Paused; }));
}

void DownloadManager::pause(int row) {
  if (row < 0 || row >= entries_.size()) return;
  Entry& entry = entries_[row];
  if (entry.status != Queued && entry.status != Running) return;
  bool running = false;
  {
    const QMutexLocker lock(&mutex_);
    queue_.removeIf([&entry](const Job& job) { return job.run == entry.run; });
    running = running_.contains(entry.run);
    if (running) paused_.insert(entry.run);
  }
  if (running) stopProcess(entry.run);
  owl::core::applog::info(owl::core::applog::kJobs, "downloads: #{} pause{}",
                          entry.id, running ? " (running)" : "");
  entry.status = Paused;
  entry.detail = tr("Paused");
  emit dataChanged(index(row), index(row));
  save();
  emit countsChanged();
  updateService();
}

void DownloadManager::resume(int row) {
  if (row < 0 || row >= entries_.size()) return;
  Entry& entry = entries_[row];
  if (entry.status != Paused) return;
  owl::core::applog::info(owl::core::applog::kJobs, "downloads: #{} resume",
                          entry.id);
  entry.run = newRun();
  entry.status = Queued;
  entry.detail = tr("Waiting");
  emit dataChanged(index(row), index(row));
  enqueue(entry);
  save();
  emit countsChanged();
  updateService();
}

void DownloadManager::pauseAll() {
  for (int row = 0; row < entries_.size(); ++row) pause(row);
}

void DownloadManager::resumeAll() {
  // entries_ is newest first: the oldest go first.
  for (int row = static_cast<int>(entries_.size()) - 1; row >= 0; --row) {
    resume(row);
  }
}

QString DownloadManager::workPath(int row) const {
  if (row < 0 || row >= entries_.size()) return {};
  return workPathOf(entries_.at(row).work);
}

QString DownloadManager::workPathOf(const QString& work) {
  return workRoot() + QStringLiteral("/downloads/") + work;
}

void DownloadManager::dropWork(const QString& work) {
  if (work.isEmpty()) return;
  owl::external::qt::async::start(
      *QThreadPool::globalInstance(), "delete a download",
      [path = workPathOf(work)] { QDir(path).removeRecursively(); });
}

QString DownloadManager::galleryPathOf(const QString& work) {
  return workRoot() + QStringLiteral("/gallerydl/") + work;
}

void DownloadManager::dropGalleryLeftovers() {
  QDir(workRoot() + QStringLiteral("/gallerydl")).removeRecursively();
  {
    const QMutexLocker lock(&mutex_);
    leftovers_gone_ = true;
  }
  wake_.wakeAll();
}

void DownloadManager::stopProcess(int run) {
  // Once: yt-dlp and gallery-dl share owl::async::process's registry, and a
  // second cancel, with nothing running, would be kept for the next run of
  // the id.
  owl::async::cancel_process(processId(run).toStdString());
}

bool DownloadManager::download(const QString& text) {
  const QUrl link(text.trimmed(), QUrl::StrictMode);
  if (owl::connection::link::isListPage(link)) {
    downloadList(link);
    return true;
  }
  return queue(link, QUrl(), QString(), false) > 0;
}

void DownloadManager::downloadList(const QUrl& page) {
  list_run_ = newRun();
  owl::external::qt::async::run(
      listing_, this,
      [page, process = processId(list_run_)] {
        return owl::connection::link::listPages(page, process);
      },
      [this, page](
          const std::expected<owl::connection::link::LinkList, QString>& list) {
        if (!list) {
          owl::core::applog::warning(owl::core::applog::kJobs,
                                     "downloads: the list {}: {}",
                                     page.toString(), list.error());
          emit listFailed(list.error());
          return;
        }
        // Asked for in the list's order; the newest is on top on screen.
        owl::media::thumbs::ThumbService* thumbs =
            owl::media::thumbs::ThumbService::instance();
        for (const owl::connection::link::LinkListEntry& entry :
             list->entries) {
          if (thumbs) {
            thumbs->setRemoteImage(entry.page, list->cover.isEmpty()
                                                   ? entry.thumbnail
                                                   : list->cover);
          }
          queue(entry.page, QUrl(), entry.title, false);
        }
      });
}

bool DownloadManager::downloadAndReduce(const QString& text) {
  return queue(QUrl(text.trimmed(), QUrl::StrictMode), QUrl(), QString(),
               true) > 0;
}

bool DownloadManager::downloadPost(const QString& text, bool reduce,
                                   const QString& postUrl, const QString& site,
                                   const QString& id) {
  const QUrl link(text.trimmed(), QUrl::StrictMode);
  if (site.trimmed().isEmpty() || id.trimmed().isEmpty()) {
    return queue(link, QUrl(), QString(), reduce) > 0;
  }
  owl::library::post::PostInfo post;
  // gallery-dl's category, as the server's post: rule34.xxx is rule34.
  QString name = site.trimmed().toLower();
  if (name.startsWith(u"www.")) name.remove(0, 4);
  post.site = name.section(QLatin1Char('.'), 0, 0);
  post.id = id.trimmed();
  const QUrl page(postUrl.trimmed(), QUrl::StrictMode);
  // Else made from the host (postUrlFor knows every board by it).
  post.post =
      isWebLink(page) ? page : owl::library::post::postUrlFor(name, post.id);
  // The title the script gives it, which boardTitle() reads back.
  return queue(link, QUrl(), post.site + QLatin1Char(' ') + post.id, reduce,
               post) > 0;
}

int DownloadManager::queue(const QUrl& link, const QUrl& referer,
                           const QString& title, bool reduce) {
  return queue(link, referer, title, reduce, {});
}

int DownloadManager::queue(const QUrl& link, const QUrl& referer,
                           const QString& title, bool reduce,
                           const owl::library::post::PostInfo& post) {
  if (!isWebLink(link)) return 0;
  Entry entry;
  entry.page = link;
  entry.reduce = reduce;
  if (isWebLink(referer)) entry.referer = referer;
  entry.named = !title.isEmpty();
  entry.title = entry.named ? title : link.toDisplayString();
  entry.post = post;
  // The script sent the site and the id but not the page: a Gelbooru 0.2
  // board's.
  if (entry.post.post.isEmpty() && !post.site.isEmpty() && !post.id.isEmpty()) {
    entry.post.post = owl::library::post::postUrlFor(post.site, post.id);
  }
  // One address per post, whatever search its link was opened from: the
  // same post asked again is the download it already has (the user,
  // 2026-12-22: "ainda está tendo vários downloads repetidos").
  entry.post.post = owl::library::post::canonicalPost(entry.post.post);
  if (const int had = downloadOfPost(entry.post.post); had > 0) {
    owl::core::applog::info(owl::core::applog::kJobs,
                            "downloads: post {} already #{}",
                            entry.post.post.toString(), had);
    return had;
  }
  return add(std::move(entry));
}

int DownloadManager::queueScriptPost(const QUrl& link, const QUrl& referer,
                                     const QString& title, bool reduce,
                                     const QUrl& page,
                                     const QByteArray& postJson) {
  const std::optional<owl::library::post::PostInfo> post =
      page.isEmpty() ? std::nullopt
                     : owl::library::post::postInfoFromJson(postJson, page);
  return queue(link, referer, title, reduce,
               post.value_or(owl::library::post::PostInfo{}));
}

QString DownloadManager::postAt(int row) const {
  if (row < 0 || row >= entries_.size()) return {};
  return entries_.at(row).post.post.toString();
}

void DownloadManager::openPost(int row) const {
  if (row < 0 || row >= entries_.size()) return;
  const QUrl page = entries_.at(row).post.post;
  if (page.isEmpty()) return;
  owl::core::applog::info(owl::core::applog::kJobs,
                          "downloads: opening the post {}", page.toString());
  QDesktopServices::openUrl(page);
}

bool DownloadManager::canFillTags(int row) const {
  if (row < 0 || row >= entries_.size()) return false;
  const Entry& entry = entries_.at(row);
  if (entry.status != Done || entry.file.isEmpty() ||
      !entry.post.post.isEmpty() || entry.filling) {
    return false;
  }
  // Whether MediaDb has its file is asked off the GUI thread, by fillPost():
  // here only what the entry knows.
  const std::optional<owl::library::post::BoardTitle> board =
      owl::library::post::boardTitle(entry.title);
  return board &&
         !owl::library::post::postUrlFor(board->site, board->id).isEmpty();
}

void DownloadManager::fillTags(int row) {
  if (!canFillTags(row)) return;
  Entry& entry = entries_[row];
  const std::optional<owl::library::post::BoardTitle> board =
      owl::library::post::boardTitle(entry.title);
  owl::library::post::PostInfo info;
  info.site = board->site;
  info.id = board->id;
  info.post = owl::library::post::postUrlFor(board->site, board->id);
  entry.filling = true;
  // A run of its own: what an older one reports isn't this one's.
  entry.run = newRun();
  entry.detail = tr("Filling in tags…");
  emit dataChanged(index(row), index(row));
  {
    const QMutexLocker lock(&mutex_);
    queue_.append({.id = entry.id,
                   .engine = entry.engine,
                   .run = entry.run,
                   .work = entry.work,
                   .page = entry.page,
                   .quality = entry.quality,
                   .referer = entry.referer,
                   .post = info,
                   .fill = true,
                   .file = entry.file.toLocalFile()});
  }
  wake_.wakeAll();
}

DownloadManager::Engine DownloadManager::engineOf(const QUrl& page) {
  const QString name = owl::connection::link::linkFileName(page);
  return !name.isEmpty() && owl::media::formats::mediaKindOf(name) ==
                                owl::media::formats::MediaKind::kImage
             ? Engine::kCurl
             : Engine::kYtDlp;
}

int DownloadManager::add(Entry entry) {
  entry.id = next_id_++;
  entry.engine = engineOf(entry.page);
  entry.run = newRun();
  entry.work = newWork();
  entry.quality = quality_;
  entry.detail = tr("Waiting");
  beginInsertRows(QModelIndex(), 0, 0);
  entries_.prepend(entry);
  endInsertRows();
  enqueue(entry);
  owl::core::applog::info(
      owl::core::applog::kJobs, "downloads: #{} queued: {} ({}{}{})", entry.id,
      entry.page.toString(), engineName(entry.engine),
      entry.post.post.isEmpty()
          ? QString()
          : QStringLiteral(", post %1 %2").arg(entry.post.site, entry.post.id),
      entry.reduce ? QStringLiteral(", then 1080p") : QString());
  save();
  emit countsChanged();
  emit linkAdded(entry.page);
  owl::android::notify::askForNotifications();
  updateService();
  return entry.id;
}

std::optional<DownloadManager::State> DownloadManager::state(int id) const {
  const int row = rowOf(id);
  if (row < 0) return std::nullopt;
  const Entry& entry = entries_.at(row);
  return State{entry.status, entry.progress, entry.file, entry.detail,
               entry.reduce};
}

std::optional<DownloadManager::Status> DownloadManager::postStatus(
    const QUrl& page) const {
  if (page.isEmpty()) return std::nullopt;
  // The newest first: the list is in that order. An entry of an older list
  // may keep its search in its page.
  const QUrl post = owl::library::post::canonicalPost(page);
  const auto found = std::ranges::find(entries_, post, [](const Entry& entry) {
    return owl::library::post::canonicalPost(entry.post.post);
  });
  if (found == entries_.end()) return std::nullopt;
  return found->status;
}

int DownloadManager::downloadOfPost(const QUrl& post) const {
  if (post.isEmpty()) return 0;
  const auto found =
      std::ranges::find_if(entries_, [&post](const Entry& entry) {
        if (owl::library::post::canonicalPost(entry.post.post) != post) {
          return false;
        }
        // Saved, while its file is still there; or on its way.
        return entry.status == Done
                   ? QFileInfo::exists(entry.file.toLocalFile())
                   : entry.status == Queued || entry.status == Running ||
                         entry.status == Paused;
      });
  return found == entries_.end() ? 0 : found->id;
}

bool DownloadManager::cancelById(int id) {
  const int row = rowOf(id);
  if (row < 0) return false;
  const Status status = entries_.at(row).status;
  if (status != Queued && status != Running && status != Paused) return false;
  cancel(row);
  return true;
}

void DownloadManager::enqueue(const Entry& entry) {
  {
    const QMutexLocker lock(&mutex_);
    // A post is identified first: its file, its md5, its tags.
    queue_.append({.stage = entry.post.post.isEmpty() ? Stage::kDownload
                                                      : Stage::kIdentify,
                   .id = entry.id,
                   .engine = entry.engine,
                   .run = entry.run,
                   .work = entry.work,
                   .page = entry.page,
                   .quality = entry.quality,
                   .referer = entry.referer,
                   .post = entry.post});
  }
  // All: one whose work is busy leaves it for another.
  wake_.wakeAll();
}

void DownloadManager::cancel(int row) {
  if (row < 0 || row >= entries_.size()) return;
  Entry& entry = entries_[row];
  if (entry.status != Queued && entry.status != Running &&
      entry.status != Paused) {
    return;
  }
  bool running = false;
  {
    const QMutexLocker lock(&mutex_);
    queue_.removeIf([&entry](const Job& job) { return job.run == entry.run; });
    // A paused one's run may still be ending: cancelled, not paused.
    running = running_.contains(entry.run);
    if (running) cancelled_.insert(entry.run);
  }
  if (running) {
    stopProcess(entry.run);  // Its thread drops the work.
  } else {
    dropWork(entry.work);
  }
  owl::core::applog::info(owl::core::applog::kJobs, "downloads: #{} cancel{}",
                          entry.id, running ? " (running)" : "");
  entry.status = Cancelled;
  entry.progress = -1;
  entry.detail = tr("Cancelled");
  emit dataChanged(index(row), index(row));
  save();
  emit countsChanged();
  updateService();
}

void DownloadManager::remove(int row) {
  if (row < 0 || row >= entries_.size()) return;
  // A failed one's work stays for its ↺: not off the list.
  if (entries_.at(row).status == Failed) dropWork(entries_.at(row).work);
  cancel(row);
  beginRemoveRows(QModelIndex(), row, row);
  entries_.removeAt(row);
  endRemoveRows();
  save();
  emit countsChanged();
}

void DownloadManager::retry(int row) {
  if (!canRetry(row)) return;
  Entry& entry = entries_[row];
  // A new run: the last may still be ending (a cancel kills yt-dlp), and
  // what it reports is no longer this entry's. A failed one goes on in its
  // work; a cancelled one's work went, and starts over in a new one.
  owl::core::applog::info(owl::core::applog::kJobs, "downloads: #{} retry",
                          entry.id);
  entry.run = newRun();
  if (entry.status == Cancelled) entry.work = newWork();
  entry.status = Queued;
  entry.progress = -1;
  entry.detail = tr("Waiting");
  emit dataChanged(index(row), index(row));
  enqueue(entry);
  save();
  emit countsChanged();
  updateService();
}

bool DownloadManager::canRetry(int row) const {
  if (row < 0 || row >= entries_.size()) return false;
  const Status status = entries_.at(row).status;
  return status == Failed || status == Cancelled;
}

QString DownloadManager::linkAt(int row) const {
  if (row < 0 || row >= entries_.size()) return {};
  return entries_.at(row).page.toString();
}

void DownloadManager::clearFinished() {
  for (int row = static_cast<int>(entries_.size()) - 1; row >= 0; --row) {
    const Status status = entries_.at(row).status;
    if (status == Queued || status == Running || status == Paused) continue;
    if (status == Failed) dropWork(entries_.at(row).work);
    beginRemoveRows(QModelIndex(), row, row);
    entries_.removeAt(row);
    endRemoveRows();
  }
  save();
  emit countsChanged();
}

void DownloadManager::run(Stage stage) {
  for (;;) {
    Job job;
    {
      QMutexLocker lock(&mutex_);
      // The first job whose work no run is using (a resume waits for its
      // paused run to end).
      for (;;) {
        if (quit_) return;
        // Until the first thread has removed gallery-dl's leftovers.
        if (!leftovers_gone_) {
          wake_.wait(&mutex_);
          continue;
        }
        const auto free = std::find_if(
            queue_.begin(), queue_.end(), [this, stage](const Job& queued) {
              return queued.stage == stage &&
                     !busy_works_.contains(queued.work) && mayTake(queued);
            });
        if (free != queue_.end()) {
          job = *free;
          queue_.erase(free);
          break;
        }
        wake_.wait(&mutex_);
      }
      running_.insert(job.run);
      busy_works_.insert(job.work);
      ++taking_.at(static_cast<std::size_t>(stage));
    }
    owl::core::applog::info(owl::core::applog::kJobs,
                            "downloads: #{} started ({}): {}", job.id,
                            job.fill                   ? QStringLiteral("tags")
                            : !job.post.post.isEmpty() ? QStringLiteral("post")
                                                       : engineName(job.engine),
                            job.page.toString());
    QElapsedTimer took;
    took.start();
    // As long as the network takes: yt-dlp and curl have their own timeouts.
    const owl::async::Busy busy(
        stage == Stage::kIdentify ? "identify a post" : "download",
        owl::async::kNoLimit);
    // A post read: handed to the download threads, unless it was stopped
    // while it was read (its outcome below) or needs no download.
    if (stage == Stage::kIdentify && !job.fill) {
      std::optional<Outcome> done;
      try {
        done = identifyPost(job);
      } catch (const std::exception& error) {
        owl::core::applog::warning(owl::core::applog::kJobs,
                                   "downloads: job {} threw {}", job.id,
                                   error.what());
        job.stage = Stage::kDownload;  // By its link, as if unread.
      }
      if (!done) {
        bool handed = false;
        {
          const QMutexLocker lock(&mutex_);
          running_.remove(job.run);
          busy_works_.remove(job.work);
          if (!cancelled_.contains(job.run) && !paused_.contains(job.run)) {
            queue_.append(job);
            handed = true;
            --taking_.at(static_cast<std::size_t>(stage));
          } else {
            // Stopped while read: as a run that ended so.
            running_.insert(job.run);
            busy_works_.insert(job.work);
          }
        }
        if (handed) {
          owl::core::applog::info(
              owl::core::applog::kJobs, "downloads: #{} read in {} ms{}",
              job.id, took.elapsed(),
              job.identified ? QStringLiteral(": ") + job.page.toString()
                             : QStringLiteral(", unread: by its link"));
          post(job, [](Entry& entry) {
            entry.status = Queued;
            entry.progress = -1;
            entry.detail = tr("Waiting");
          });
          wake_.wakeAll();
          continue;
        }
        done = Outcome{};
      }
      finishRun(job, stage, *done, took.elapsed());
      continue;
    }
    Outcome outcome;
    // A job that throws fails alone: the exception would leave this thread
    // (QThread::create rethrows it) and end the app, and the job, still in
    // downloads.json, would end it again at every start (2026-12-08: a
    // gallery-dl run's empty std::function, std::bad_function_call).
    try {
      outcome = job.fill                   ? fillPost(job)
                : job.identified           ? fetchIdentified(job)
                : !job.post.post.isEmpty() ? fetchPost(job)
                                           : fetchFile(job);
    } catch (const std::exception& error) {
      owl::core::applog::warning(owl::core::applog::kJobs,
                                 "downloads: job {} threw {}", job.id,
                                 error.what());
      outcome = Outcome{};
      outcome.error = tr("The download failed inside the app: %1")
                          .arg(QString::fromUtf8(error.what()));
    }
    finishRun(job, stage, outcome, took.elapsed());
  }
}

bool DownloadManager::mayTake(const Job& job) const {
  const int limit =
      job.stage == Stage::kIdentify ? kMaxIdentifying : max_running_.load();
  return taking_.at(static_cast<std::size_t>(job.stage)) < limit;
}

void DownloadManager::setMaxRunning(int count) {
  const int clamped = std::clamp(count, kMinRunning, kMaxChoice);
  if (clamped == max_running_.load()) return;
  {
    const QMutexLocker lock(&mutex_);
    max_running_ = clamped;
  }
  settings_.setValue("maxRunning", clamped);
  // Raised: threads waiting for a free place may take one now.
  wake_.wakeAll();
  emit maxRunningChanged();
}

void DownloadManager::finishRun(const Job& job, Stage stage, Outcome outcome,
                                qint64 ms) {
  {
    const QMutexLocker lock(&mutex_);
    --taking_.at(static_cast<std::size_t>(stage));
    running_.remove(job.run);
    busy_works_.remove(job.work);
    if (cancelled_.remove(job.run)) outcome.cancelled = true;
    if (paused_.remove(job.run)) outcome.paused = true;
  }
  logOutcome(job, outcome, ms);
  // Cancelled: the part isn't wanted. Here, now that nothing writes in it.
  if (outcome.cancelled) QDir(workPathOf(job.work)).removeRecursively();
  wake_.wakeAll();  // A job of the same work may go now.
  QMetaObject::invokeMethod(
      this,
      [this, job, outcome] {
        if (job.fill) {
          finishFill(job, outcome);
        } else {
          finish(job, outcome);
        }
      },
      Qt::QueuedConnection);
}

QString DownloadManager::engineName(Engine engine) {
  return engine == Engine::kCurl ? QStringLiteral("curl")
                                 : QStringLiteral("yt-dlp");
}

void DownloadManager::logOutcome(const Job& job, const Outcome& outcome,
                                 qint64 ms) {
  if (outcome.cancelled) {
    owl::core::applog::info(owl::core::applog::kJobs,
                            "downloads: #{} cancelled after {} ms", job.id, ms);
  } else if (outcome.paused && outcome.file.isEmpty()) {
    owl::core::applog::info(owl::core::applog::kJobs,
                            "downloads: #{} paused after {} ms", job.id, ms);
  } else if (!outcome.error.isEmpty()) {
    owl::core::applog::warning(
        owl::core::applog::kJobs, "downloads: #{} failed in {} ms: {} ({})",
        job.id, ms, outcome.error.left(300), job.page.toString());
  } else {
    owl::core::applog::info(
        owl::core::applog::kJobs, "downloads: #{} done in {} ms: {}, {} KB{}",
        job.id, ms, outcome.file, QFileInfo(outcome.file).size() / 1024,
        outcome.already ? QStringLiteral(" (already there)") : QString());
  }
}

DownloadManager::Outcome DownloadManager::fetchFile(const Job& job) {
  return job.engine == Engine::kCurl ? fetchCurl(job) : fetch(job);
}

bool DownloadManager::stopped(const Job& job) const {
  const QMutexLocker lock(&mutex_);
  return cancelled_.contains(job.run) || paused_.contains(job.run);
}

QString DownloadManager::tagsNote(const QString& file, int tags, bool in_file) {
  if (!in_file) return tr("Tags in the app only");
  return tr("Done · %1")
             .arg(QLocale().formattedDataSize(QFileInfo(file).size())) +
         QStringLiteral(" · ") + tr("%n tag(s)", nullptr, tags);
}

DownloadManager::Outcome DownloadManager::fetchPost(const Job& job) {
  using owl::library::database::MediaDb;
  namespace board = owl::library::post;
  Outcome outcome;
  // Asked here, off the GUI thread: the database is a file.
  MediaDb* const db = MediaDb::instance();
  if (db) {
    if (const std::optional<MediaDb::KeptPost> kept =
            db->postByUrl(job.post.post)) {
      outcome.file = kept->path;
      outcome.note = tr("Already downloaded");
      outcome.already = true;
      return outcome;
    }
  }
  // gallery-dl first, with the script's tags or without (the user,
  // 2026-12-14: "Faz o app baixar pelo gallery dl se for img board"): it
  // reads the file's link from the site, with its tags, where the script's
  // link may name an extension the server doesn't have (a 404).
  Outcome gallery = fetchGallery(job);
  if (gallery.error.isEmpty() || stopped(job)) return gallery;
  owl::core::applog::info(owl::core::applog::kJobs,
                          "gallery-dl: {}; the file by its link",
                          gallery.error.left(200));
  // Then by the file's own link (the design: losing the download because of
  // the tags would be a failure), with the script's tags if it sent them.
  if (job.post.tags.isEmpty()) {
    outcome = fetchFile(job);
    if (outcome.error.isEmpty()) outcome.note = tr("No tags");
    return outcome;
  }
  return fetchAndImport(job);
}

DownloadManager::Outcome DownloadManager::fetchAndImport(const Job& job) {
  namespace board = owl::library::post;
  owl::library::database::MediaDb* const db =
      owl::library::database::MediaDb::instance();
  Outcome outcome = fetchFile(job);
  if (!outcome.error.isEmpty()) return outcome;
  // yt-dlp and libcurl have put it in its folder already: tagged in place.
  const board::Import imported =
      board::importPost({outcome.file}, job.post, {}, {}, db, /*move=*/false);
  if (imported.files.isEmpty()) {
    owl::core::applog::info(owl::core::applog::kJobs, "post import: {}",
                            imported.error);
    outcome.note = tr("No tags");
    return outcome;
  }
  const board::ImportedFile& file = imported.files.front();
  if (!file.redownload) {
    outcome.note = tagsNote(file.path, file.tags, file.inFile);
    return outcome;
  }
  // The write may have damaged it: downloaded again (the user's call,
  // 2026-11-25), the tags then in the database only.
  owl::core::applog::info(
      owl::core::applog::kJobs,
      "post import: writing the tags failed on {}; downloaded again",
      file.path);
  QFile::remove(file.path);
  if (stopped(job)) return outcome;
  post(job, [](Entry& entry) {
    entry.progress = -1;
    entry.detail = tr("Downloading again…");
  });
  Outcome again = fetchFile(job);
  if (!again.error.isEmpty()) return again;
  board::importPost({again.file}, job.post, {}, {}, db, /*move=*/false,
                    /*writeTags=*/false);
  again.note = tr("Tags in the app only");
  return again;
}

DownloadManager::Outcome DownloadManager::fetchGallery(const Job& job) {
  namespace board = owl::library::post;
  namespace gallery = owl::connection::gallery::gallerydl;
  Outcome outcome;
  post(job, [](Entry& entry) {
    entry.status = Running;
    entry.progress = -1;  // gallery-dl says no percent.
    entry.detail = tr("Fetching the post…");
  });
  // Read now, as fetch() does: a folder chosen while it waited counts.
  const Destination videos = destinationOf(Videos);
  const Destination pictures = destinationOf(Pictures);
  for (const Destination& folder : {videos, pictures}) {
    if (!folder.chosen) QDir().mkpath(folder.path);
  }
  const QString dir = galleryPathOf(job.work);
  owl::library::database::MediaDb* const db =
      owl::library::database::MediaDb::instance();
  const owl::connection::gallery::BoardLogin login =
      boardLoginFor(job.post.site);
  // gallery-dl's .json has the tags without their types (tags=false, its
  // page challenged by Cloudflare): the script's, which have them, else
  // rule34's API's, with the key.
  QList<board::PostTag> typed = job.post.tags;
  if (typed.isEmpty() && isRule34(job.post.site) && !login.apiKey.isEmpty() &&
      !job.post.id.isEmpty()) {
    if (const std::optional<board::PostInfo> found =
            owl::connection::gallery::tagapi::lookUp(job.post.id, {}, login)
                .post) {
      typed = found->tags;
    }
  }
  // Twice at most: again, untagged, when a write may have damaged a file.
  for (const bool write : {true, false}) {
    QDir(dir).removeRecursively();  // An earlier run's.
    const gallery::Run run =
        gallery::run(job.post.post, dir, false, processId(job.run), login);
    if (!run.error.isEmpty() || run.files.isEmpty()) {
      QDir(dir).removeRecursively();
      outcome.error =
          run.error.isEmpty() ? tr("gallery-dl brought no file.") : run.error;
      return outcome;
    }
    // Moved into the folders, the run's folder gone.
    const board::Import imported = board::importGalleryRun(
        run, job.post.post, videos.path, pictures.path, db, write, typed);
    if (imported.files.isEmpty()) {
      outcome.error = imported.error;
      return outcome;
    }
    const bool damaged = std::ranges::any_of(
        imported.files,
        [](const board::ImportedFile& file) { return file.redownload; });
    if (write && damaged) {
      owl::core::applog::info(
          owl::core::applog::kJobs,
          "post import: writing the tags failed; downloaded again");
      // All of the post's files: imported again, they'd come twice.
      for (const board::ImportedFile& file : imported.files) {
        QFile::remove(file.path);
      }
      if (stopped(job)) {
        outcome.error = tr("Stopped.");
        return outcome;
      }
      post(job, [](Entry& entry) { entry.detail = tr("Downloading again…"); });
      continue;
    }
    const board::ImportedFile& first = imported.files.front();
    outcome.file = first.path;
    outcome.note = tagsNote(first.path, first.tags, write && first.inFile);
    return outcome;
  }
  return outcome;
}

DownloadManager::Identified DownloadManager::identify(const Job& job) {
  namespace board = owl::library::post;
  namespace gallery = owl::connection::gallery::gallerydl;
  Identified found;
  const owl::connection::gallery::BoardLogin login =
      boardLoginFor(job.post.site);
  std::optional<board::PostInfo>& info = found.info;
  // rule34's API first, with the user's key: the tags with their types in
  // one request, where gallery-dl reads the post's page, which Cloudflare
  // challenges. gallery-dl when it can't.
  if (isRule34(job.post.site) && !login.apiKey.isEmpty()) {
    info =
        owl::connection::gallery::tagapi::lookUp(job.post.id, {}, login).post;
    if (info) info->post = job.post.post;
  }
  if (!info) {
    const QString dir = galleryPathOf(job.work);
    QDir(dir).removeRecursively();
    const gallery::Run run = gallery::run(
        job.post.post, dir, /*metadataOnly=*/true, processId(job.run), login);
    if (run.error.isEmpty()) {
      QFile json(run.metadata);
      if (!run.metadata.isEmpty() && json.open(QIODevice::ReadOnly)) {
        info = board::postInfoFromJson(json.readAll(), job.post.post);
      }
    }
    // The .json was a temporary cache.
    QDir(dir).removeRecursively();
    if (!run.error.isEmpty()) {
      found.error = run.error;
      return found;
    }
    if (!info) found.error = tr("gallery-dl brought no tags.");
  }
  return found;
}

std::optional<DownloadManager::Outcome> DownloadManager::identifyPost(
    Job& job) {
  using owl::library::database::MediaDb;
  post(job, [](Entry& entry) {
    entry.status = Running;
    entry.progress = -1;
    entry.detail = tr("Reading the post…");
  });
  MediaDb* const db = MediaDb::instance();
  const auto already = [](const MediaDb::KeptPost& kept) {
    Outcome outcome;
    outcome.file = kept.path;
    outcome.note = tr("Already downloaded");
    outcome.already = true;
    return outcome;
  };
  // Asked here, off the GUI thread: the database is a file.
  if (db) {
    if (const std::optional<MediaDb::KeptPost> kept =
            db->postByUrl(job.post.post)) {
      return already(*kept);
    }
  }
  job.stage = Stage::kDownload;
  const Identified found = identify(job);
  if (stopped(job)) return std::nullopt;  // Its thread ends it as stopped.
  if (!found.info || found.info->file.isEmpty()) {
    // The download stage reads it the way it always did (gallery-dl's whole
    // run, else the script's link).
    owl::core::applog::info(
        owl::core::applog::kJobs, "downloads: #{} not read: {}", job.id,
        found.error.isEmpty() ? QStringLiteral("no file's link")
                              : found.error.left(200));
    return std::nullopt;
  }
  // The same file under another post, or another address of this one (the
  // user, 2026-12-22: "ainda está tendo vários downloads repetidos").
  if (db && !found.info->md5.isEmpty()) {
    if (const std::optional<MediaDb::KeptPost> kept =
            db->postByMd5(found.info->md5)) {
      return already(*kept);
    }
  }
  owl::library::post::PostInfo read = *found.info;
  read.post = job.post.post;
  // The script's tags have their kinds; the API's too; gallery-dl's not.
  if (!job.post.tags.isEmpty()) read.tags = job.post.tags;
  if (read.source.isEmpty()) read.source = job.post.source;
  if (read.site.isEmpty()) read.site = job.post.site;
  if (read.id.isEmpty()) read.id = job.post.id;
  job.post = read;
  job.page = found.info->file;
  job.engine = engineOf(job.page);
  // The boards' file servers want the site as the Referer (a video's 403s
  // without it).
  if (job.referer.isEmpty()) job.referer = job.post.post;
  job.identified = true;
  return std::nullopt;
}

DownloadManager::Outcome DownloadManager::fetchIdentified(const Job& job) {
  return fetchAndImport(job);
}

DownloadManager::Outcome DownloadManager::fillPost(const Job& job) {
  using owl::library::database::MediaDb;
  namespace board = owl::library::post;
  namespace gallery = owl::connection::gallery::gallerydl;
  Outcome outcome;
  outcome.file = job.file;
  MediaDb* const db = MediaDb::instance();
  // Kept by another way (the file browser's import, a later download): its
  // post, without gallery-dl.
  if (db) {
    if (const std::optional<MediaDb::KeptPost> kept =
            db->postOfFile(job.file)) {
      outcome.post = kept->info;
      outcome.note =
          tagsNote(job.file, static_cast<int>(kept->info.tags.size()), false);
      return outcome;
    }
  }
  const Identified found = identify(job);
  if (!found.info) {
    outcome.error = found.error;
    return outcome;
  }
  const std::optional<board::PostInfo>& info = found.info;
  // The user's file, kept for long: a write that fails puts it back as it
  // was (kSafe), never downloaded again.
  const board::Import imported =
      board::importPost({job.file}, *info, {}, {}, db, /*move=*/false,
                        /*writeTags=*/true, board::TagWrite::kSafe);
  if (imported.files.isEmpty()) {
    outcome.error = imported.error;
    return outcome;
  }
  const board::ImportedFile& file = imported.files.front();
  outcome.post = *info;
  outcome.note = tagsNote(file.path, file.tags, file.inFile);
  return outcome;
}

DownloadManager::Outcome DownloadManager::fetch(const Job& job) {
  Outcome outcome;
  post(job, [](Entry& entry) {
    entry.status = Running;
    entry.detail = tr("Starting…");
  });
  // Read now, so a folder chosen while it waited counts. A chosen one that
  // went away fails it; the default is made.
  const Destination folder = destinationOf(Videos);
  if (!folder.chosen) QDir().mkpath(folder.path);
  if (!QFileInfo(folder.path).isDir() || !QFileInfo(folder.path).isWritable()) {
    outcome.error = tr("Can't write to %1.").arg(folder.path);
    return outcome;
  }
  outcome.error =
      owl::connection::web::ytdlp::prepare([this, &job](const QString& status) {
        post(job, [status](Entry& entry) { entry.detail = status; });
      });
  if (!outcome.error.isEmpty()) return outcome;
  {
    const QMutexLocker lock(&mutex_);
    if (cancelled_.contains(job.run) || paused_.contains(job.run)) {
      return outcome;  // While yt-dlp got ready.
    }
  }

  // yt-dlp writes in the download's work folder and moves the file to the
  // videos' folder once whole: that folder never holds a partial file. The
  // work stays between runs (a pause, a failure, closing the app): yt-dlp
  // goes on from its .part files (--continue, its default).
  const QString work = workPathOf(job.work);
  QDir().mkpath(work);
  const QString path_file = work + QLatin1String("/path.txt");
  QFile::remove(path_file);  // An earlier run's.

  // On the thread that reads yt-dlp's output. HD comes in two parts, the
  // video then the audio, each from 0 to 100%, then joined.
  int posted_percent = -1;
  int part = 0;
  QElapsedTimer since_post;
  const auto on_line = [this, &job, &posted_percent, &part,
                        &since_post](const QString& line) {
    static const QRegularExpression kDestination(
        QStringLiteral(R"(^\[download\] Destination: (.+)$)"));
    static const QRegularExpression kAlready(
        QStringLiteral(R"(^\[download\] (.+) has already been downloaded)"));
    static const QRegularExpression kProgress(
        QStringLiteral(R"(^\[download\]\s+([\d.]+)%(?:\s+of\s+~?\s*(\S+))?)"
                       R"((?:\s+at\s+(\S+))?(?:\s+ETA\s+(\S+))?)"));
    if (const auto destination = kDestination.match(line);
        destination.hasMatch()) {
      ++part;
      posted_percent = -1;
      post(job, [title = titleOf(destination.captured(1))](Entry& entry) {
        if (!entry.named) entry.title = title;
        entry.progress = 0;
      });
    } else if (const auto already = kAlready.match(line); already.hasMatch()) {
      post(job, [title = titleOf(already.captured(1))](Entry& entry) {
        if (!entry.named) entry.title = title;
        entry.progress = 1;
      });
    } else if (line.startsWith(QLatin1String("[Merger]"))) {
      post(job, [](Entry& entry) {
        entry.progress = -1;
        entry.detail = tr("Joining video and audio…");
      });
    } else if (line.startsWith(QLatin1String("[MoveFiles]"))) {
      post(job, [](Entry& entry) {
        entry.progress = -1;
        entry.detail = tr("Saving…");
      });
    } else if (const auto report = kProgress.match(line); report.hasMatch()) {
      const double percent = report.captured(1).toDouble();
      if (static_cast<int>(percent) == posted_percent && since_post.isValid() &&
          since_post.elapsed() < kPostIntervalMs) {
        return;
      }
      posted_percent = static_cast<int>(percent);
      since_post.start();
      QString detail =
          progressText(static_cast<int>(percent), report.captured(2),
                       report.captured(3), report.captured(4));
      if (part > 1) detail = tr("Part %1: %2").arg(part).arg(detail);
      post(job, [progress = percent / 100,
                 detail = std::move(detail)](Entry& entry) {
        entry.progress = progress;
        entry.detail = detail;
      });
    }
  };
  // YouTube first without its JS challenge, then with it when that fails
  // the way the challenge can fix, such as a 403 on the file (ytdlpattempts.h);
  // other sites once.
  const QList<owl::connection::web::ytdlp::Attempt> attempts =
      owl::connection::web::ytdlp::attemptsFor(job.page);
  owl::connection::web::ytdlp::Run run;
  // The sound alone gets its cover and its tags (the user, 2026-12-24: "E
  // capa do album").
  bool dressed = job.quality == AudioOnly;
  for (qsizetype i = 0; i < attempts.size(); ++i) {
    QStringList options = attempts[i].options;
    if (dressed) options << owl::connection::web::ytdlp::songOptions(job.page);
    options << QStringLiteral("--no-playlist") << QStringLiteral("-f")
            << formatFor(job.quality)
            // Video and audio joined (by FFmpeg) into an MP4, which every
            // player opens.
            << QStringLiteral("--merge-output-format")
            << QStringLiteral("mp4")
            // Each progress report on a line of its own (QProcess reads
            // lines).
            << QStringLiteral("--newline")
            // Dated today, not on the video's upload: newest first in the
            // browser.
            << QStringLiteral("--no-mtime")
            // Android's shared storage refuses names with :*?"<>|.
            << QStringLiteral("--windows-filenames") << QStringLiteral("-P")
            << QStringLiteral("home:") + folder.path << QStringLiteral("-P")
            << QStringLiteral("temp:") + work << QStringLiteral("-o")
            << owl::connection::web::ytdlp::outputTemplate(job.page)
            << owl::connection::web::ytdlp::directFileOptions(job.page)
            // Where it went, once moved. Not --print, which would silence the
            // progress (it implies --quiet).
            << QStringLiteral("--print-to-file")
            << QStringLiteral("after_move:filepath") << path_file;
    if (!job.referer.isEmpty()) {
      // The site, which its fast file host wants (Image Board Helper sends
      // the file's link itself; yt-dlp's generic extractor takes it as it
      // is), on every request of the run, the download's included.
      options << QStringLiteral("--referer")
              << job.referer.toString(QUrl::FullyEncoded);
    }
    run = owl::connection::web::ytdlp::run(job.page, options,
                                           processId(job.run), on_line);
    // The song came, only its cover or its tags couldn't be put in: again
    // without, which finds it there.
    if (dressed && run.error.contains(QLatin1String("Postprocessing"),
                                      Qt::CaseInsensitive)) {
      owl::core::applog::warning(owl::core::applog::kJobs,
                                 "yt-dlp: {}; again, without the cover",
                                 run.error.left(200));
      dressed = false;
      --i;
      continue;
    }
    if (run.error.isEmpty() || i + 1 == attempts.size() ||
        !owl::connection::web::ytdlp::worthRetrying(run.error)) {
      break;
    }
    {
      const QMutexLocker lock(&mutex_);
      if (cancelled_.contains(job.run) || paused_.contains(job.run)) break;
    }
    owl::core::applog::info(
        owl::core::applog::kJobs,
        "yt-dlp: {}; again, with YouTube's challenge solved",
        run.error.left(200));
    QDir(work).removeRecursively();
    part = 0;
    posted_percent = -1;
    post(job, [](Entry& entry) {
      entry.progress = -1;
      entry.detail = tr("Trying again…");
    });
  }
  if (run.error.isEmpty()) {
    QFile file(path_file);
    if (file.open(QIODevice::ReadOnly)) {
      outcome.file = QString::fromUtf8(file.readLine()).trimmed();
    }
    if (outcome.file.isEmpty() || !QFileInfo::exists(outcome.file)) {
      outcome.error = tr("yt-dlp didn't say where it saved the file.");
    }
  } else {
    outcome.error = run.error;
  }
  // Saved: the work is done with. Else it stays for the next run.
  if (outcome.error.isEmpty()) QDir(work).removeRecursively();
  return outcome;
}

DownloadManager::Outcome DownloadManager::fetchCurl(const Job& job) {
  Outcome outcome;
  post(job, [](Entry& entry) {
    entry.status = Running;
    entry.detail = tr("Starting…");
  });
  const QString name = owl::connection::link::storageSafeName(
      owl::connection::link::linkFileName(job.page));
  // A GIF moves: it goes with the videos.
  const bool gif = QFileInfo(name).suffix().compare(QLatin1String("gif"),
                                                    Qt::CaseInsensitive) == 0;
  const Destination folder = destinationOf(gif ? Videos : Pictures);
  if (!folder.chosen) QDir().mkpath(folder.path);
  if (!QFileInfo(folder.path).isDir() || !QFileInfo(folder.path).isWritable()) {
    outcome.error = tr("Can't write to %1.").arg(folder.path);
    return outcome;
  }
  const QString target = folder.path + u'/' + name;
  if (QFileInfo::exists(target)) {  // Saved before: as yt-dlp does.
    outcome.file = target;
    return outcome;
  }
  const QString work = workPathOf(job.work);
  QDir().mkpath(work);
  const QString part = work + u'/' + name + QLatin1String(".part");
  QElapsedTimer since_post;
  const owl::connection::web::filefetch::Result result =
      owl::connection::web::filefetch::fetch(
          job.page, part, job.referer,
          [this, &job, &since_post](
              const owl::connection::web::filefetch::Progress& progress) {
            {
              const QMutexLocker lock(&mutex_);
              // The analyzer guesses this null in the callback; it never is.
              // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage)
              if (cancelled_.contains(job.run) || paused_.contains(job.run)) {
                return false;  // Stopped: the part stays (or its run drops it).
              }
            }
            if (since_post.isValid() &&
                since_post.elapsed() < kPostIntervalMs) {
              return true;
            }
            since_post.start();
            const QLocale locale;
            QString detail =
                progress.total > 0
                    ? tr("%1 of %2")
                          .arg(locale.formattedDataSize(progress.received),
                               locale.formattedDataSize(progress.total))
                    : locale.formattedDataSize(progress.received);
            if (progress.bytes_per_second > 0) {
              detail += QStringLiteral(" · %1/s").arg(locale.formattedDataSize(
                  static_cast<qint64>(progress.bytes_per_second)));
            }
            const double fraction =
                progress.total > 0 ? static_cast<double>(progress.received) /
                                         static_cast<double>(progress.total)
                                   : -1;
            post(job, [fraction, detail](Entry& entry) {
              entry.progress = fraction;
              entry.detail = detail;
            });
            return true;
          });
  if (result.stopped) {
    outcome.error = tr("Stopped.");
    return outcome;
  }
  if (!result.error.isEmpty()) {
    outcome.error = result.error;
    return outcome;
  }
  // Whole: into the folder. The same picture saved meanwhile (asked twice)
  // is the same file.
  if (!QFile::rename(part, target)) {
    if (!QFileInfo::exists(target) &&
        (!QFile::copy(part, target) || !QFile::remove(part))) {
      outcome.error = tr("Can't write to %1.").arg(folder.path);
      return outcome;
    }
  }
  QDir(work).removeRecursively();
  outcome.file = target;
  return outcome;
}

void DownloadManager::post(const Job& job, std::function<void(Entry&)> change) {
  QMetaObject::invokeMethod(
      this,
      [this, id = job.id, run = job.run, change = std::move(change)] {
        const int row = rowOf(id);
        if (row < 0) return;
        const Entry& entry = entries_.at(row);
        // Another run's late line, or one stopped by the user.
        if (entry.run != run || entry.status == Cancelled ||
            entry.status == Paused) {
          return;
        }
        change(entries_[row]);
        emit dataChanged(index(row), index(row));
        updateService();
      },
      Qt::QueuedConnection);
}

void DownloadManager::finish(const Job& job, const Outcome& outcome) {
  const int row = rowOf(job.id);
  Entry* entry = row < 0 ? nullptr : &entries_[row];
  if (outcome.cancelled || !entry || entry->status == Cancelled) {
    // Cancelled after yt-dlp had ended: the user doesn't want the file. One
    // the database had was there before: it stays.
    if (!outcome.file.isEmpty() && !outcome.already) {
      QFile::remove(outcome.file);
    }
    return;
  }
  // An older run (paused, then resumed): the new one reports.
  if (entry->run != job.run) return;
  const bool kept = outcome.error.isEmpty() && !outcome.file.isEmpty();
  // Paused as it ended: saved, it is done; else it stays paused.
  if (outcome.paused && !kept) return;
  if (outcome.error.isEmpty()) {
    entry->status = Done;
    if (!entry->named) entry->title = titleOf(outcome.file);
    emit linkNamed(entry->page, entry->title);
    entry->file = QUrl::fromLocalFile(outcome.file);
    entry->progress = 1;
    entry->detail = !outcome.note.isEmpty()
                        ? outcome.note
                        : tr("Done · %1")
                              .arg(QLocale().formattedDataSize(
                                  QFileInfo(outcome.file).size()));
    if (owl::media::thumbs::ThumbService* thumbs =
            owl::media::thumbs::ThumbService::instance()) {
      thumbs->want({entry->file});
    }
  } else {
    entry->status = Failed;
    entry->progress = -1;
    entry->detail = outcome.error;
  }
  emit dataChanged(index(row), index(row));
  save();
  emit countsChanged();
  updateService();
  // One the app had already was offered (or converted) then.
  if (entry->status == Done && !outcome.already) {
    emit saved(entry->file, entry->reduce);
  } else if (entry->status == Failed) {
    emit lost();
  }
}

void DownloadManager::finishFill(const Job& job, const Outcome& outcome) {
  const int row = rowOf(job.id);
  if (row < 0) return;  // Taken off the list meanwhile.
  Entry& entry = entries_[row];
  if (entry.run != job.run) return;
  entry.filling = false;
  if (outcome.cancelled || outcome.paused) {
    // Closing the app: as it was, to be asked again.
    entry.detail = tr("Done · %1")
                       .arg(QLocale().formattedDataSize(
                           QFileInfo(entry.file.toLocalFile()).size()));
  } else if (!outcome.error.isEmpty()) {
    entry.detail = tr("Couldn't fill in the tags: %1").arg(outcome.error);
  } else {
    entry.post = outcome.post.value_or(job.post);
    entry.detail = outcome.note;
  }
  emit dataChanged(index(row), index(row));
  save();
}

int DownloadManager::rowOf(int id) const {
  for (int row = 0; row < entries_.size(); ++row) {
    if (entries_.at(row).id == id) return row;
  }
  return -1;
}

void DownloadManager::save() {
  // Written within a second, off the GUI thread (StateFile).
  list_file_.markDirty();
}

void DownloadManager::load() {
  std::vector<SavedDownload> list;
  bool migrated = false;
  if (list_file_.exists()) {
    // Fields a later version adds are no reason to lose the list.
    auto read = owl::core::readState<std::vector<SavedDownload>>(list_file_);
    if (read) {
      list = std::move(*read);
    }
  } else {
    // Until 2026-10-18 the list was in QSettings: moved out of them below,
    // once downloads.json is on the disk.
    const QVariantList old = settings_.value("list").toList();
    for (const QVariant& item : old) {
      const QVariantMap map = item.toMap();
      list.push_back({map.value("page").toString().toStdString(),
                      map.value("title").toString().toStdString(),
                      map.value("status").toInt(), map.value("quality").toInt(),
                      map.value("detail").toString().toStdString(),
                      map.value("file").toString().toStdString()});
    }
    migrated = !old.isEmpty();
  }
  // A copy on the GUI thread; the JSON is made on the writing thread.
  list_file_.setSnapshot([this] {
    std::vector<SavedDownload> state;
    state.reserve(static_cast<size_t>(entries_.size()));
    for (const Entry& entry : std::as_const(entries_)) {
      // One under way at the end of the run is taken up again next time.
      const Status status = entry.status == Running ? Queued : entry.status;
      // Named fields: a field added or moved can't take another's value.
      state.push_back(
          {.page = entry.page.toString(QUrl::FullyEncoded).toStdString(),
           .title = entry.title.toStdString(),
           .status = static_cast<int>(status),
           .quality = static_cast<int>(entry.quality),
           .detail = entry.detail.toStdString(),
           .file = entry.file.toLocalFile().toStdString(),
           .reduce = entry.reduce,
           .referer = entry.referer.toString(QUrl::FullyEncoded).toStdString(),
           .named = entry.named,
           .work = entry.work.toStdString(),
           .post = entry.post.post.toString(QUrl::FullyEncoded).toStdString(),
           .post_site = entry.post.site.toStdString(),
           .post_id = entry.post.id.toStdString(),
           .post_source =
               entry.post.source.toString(QUrl::FullyEncoded).toStdString(),
           .post_file =
               entry.post.file.toString(QUrl::FullyEncoded).toStdString(),
           .post_md5 = entry.post.md5.toStdString(),
           .post_tags = tagTexts(entry.post.tags)});
    }
    return owl::core::writeState(std::move(state));
  });
  for (const SavedDownload& item : list) {
    Entry entry;
    entry.id = next_id_++;
    entry.page = QUrl(QString::fromStdString(item.page));
    entry.title = QString::fromStdString(item.title);
    entry.status = owl::core::enumOr(item.status, Failed);
    entry.quality = owl::core::enumOr(item.quality, Up1080);
    entry.detail = QString::fromStdString(item.detail);
    entry.reduce = item.reduce;
    entry.referer = QUrl(QString::fromStdString(item.referer));
    entry.named = item.named;
    entry.post.post = QUrl(QString::fromStdString(item.post));
    entry.post.site = QString::fromStdString(item.post_site);
    entry.post.id = QString::fromStdString(item.post_id);
    entry.post.source = QUrl(QString::fromStdString(item.post_source));
    entry.post.file = QUrl(QString::fromStdString(item.post_file));
    entry.post.md5 = QString::fromStdString(item.post_md5);
    for (const std::string& tag : item.post_tags) {
      entry.post.tags.append(
          owl::library::post::postTagFromText(QString::fromStdString(tag)));
    }
    entry.run = newRun();
    entry.engine = engineOf(entry.page);
    // One saved before 2026-11-18 had no work of its own.
    entry.work =
        item.work.empty() ? newWork() : QString::fromStdString(item.work);
    const QString file = QString::fromStdString(item.file);
    if (!file.isEmpty()) entry.file = QUrl::fromLocalFile(file);
    if (entry.status == Done && !QFileInfo::exists(file)) continue;  // Gone.
    if (entry.status == Queued) {
      entry.detail = tr("Waiting");
    } else if (entry.status == Done) {
      entry.progress = 1;
    }
    entries_.append(entry);
  }
  // Newest first on screen; the oldest goes first.
  QList<QUrl> saved;
  for (const auto& entrie : std::ranges::reverse_view(entries_)) {
    if (entrie.status == Queued) enqueue(entrie);
    if (entrie.status == Done) saved.append(entrie.file);
  }
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    thumbs->want(saved);
  }
  // Written from entries_, before the old copy goes.
  if (migrated) {
    list_file_.markDirty();
    list_file_.flushAndWait();  // Once, on the first run of this version.
    settings_.remove("list");
  }
}

void DownloadManager::updateService() {
  const int waiting = active();
  if (waiting == 0) {
    service_.hide();
    return;
  }
  const auto running =
      std::find_if(entries_.cbegin(), entries_.cend(),
                   [](const Entry& entry) { return entry.status == Running; });
  const auto running_count =
      std::count_if(entries_.cbegin(), entries_.cend(),
                    [](const Entry& entry) { return entry.status == Running; });
  const QString title =
      waiting > 1 ? tr("Downloading %1 links").arg(waiting) : tr("Downloading");
  // One under way: its title and progress; several: how many run and wait.
  QString text;
  int percent = -1;
  if (running_count > 1) {
    text = tr("%1 running · %2 waiting")
               .arg(running_count)
               .arg(waiting - running_count);
  } else if (running != entries_.cend()) {
    text = running->title + QStringLiteral(" · ") + running->detail;
    if (running->progress >= 0) {
      percent = static_cast<int>(running->progress * 100);
    }
  } else {
    text = tr("Waiting");
  }
  service_.show(title, text, percent);
}

}  // namespace owl::jobs

namespace owl::jobs {

// Prioritize downloads: its tests first, against these empty bodies.
double DownloadManager::rushLeftMs() const { return 0; }
void DownloadManager::prioritize() {}
void DownloadManager::stopPriority() {}
void DownloadManager::closeRush() {}
void DownloadManager::setRushSourceForTest(
    std::function<owl::core::MemoryNow()> /*memory*/,
    std::function<std::vector<owl::async::process_info>()> /*processes*/) {}
void DownloadManager::serviceTimedOutForTest() {}
std::optional<PythonKind> DownloadManager::pythonOf(const Job& /*job*/) {
  return std::nullopt;
}

}  // namespace owl::jobs

#include "moc_downloadmanager.cpp"  // IWYU pragma: keep

// SPDX-License-Identifier: BSD-3-Clause

#include "fileactions.h"

#include <QDateTime>
#include <QDir>
#include <QDirListing>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QMetaObject>
#include <QMimeDatabase>
#include <QMimeType>

#include "documents.h"
#include "filebrowser.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "playqueue.h"
#include "reducemanager.h"
#include "timetext.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include "jnicall.h"
#else
#include <QDesktopServices>
#endif

namespace {

FileAction action(const QString& key, const QString& text,
                  const QString& ask = QString(),
                  const QString& question = QString(), bool danger = false) {
  return {key, text, QString(), ask, question, danger};
}

FileAction withIcon(FileAction action, const char* icon) {
  action.icon = QString::fromLatin1(icon);
  return action;
}

// Where name goes in folder: name itself, or "name (2).ext", "name (3).ext"…
// when taken.
QString freeTarget(const QString& folder, const QString& name) {
  const QFileInfo info(name);
  const bool has_suffix =
      !info.suffix().isEmpty() && !name.startsWith(QLatin1Char('.'));
  const QString base = has_suffix ? info.completeBaseName() : name;
  const QString suffix =
      has_suffix ? QLatin1Char('.') + info.suffix() : QString();
  QString target = folder + QLatin1Char('/') + name;
  for (int n = 2; QFileInfo::exists(target); ++n) {
    target = folder + QLatin1Char('/') + base + QStringLiteral(" (%1)").arg(n) +
             suffix;
  }
  return target;
}

// Copies a file, or a folder and all it holds.
bool copyPath(const QString& from, const QString& to) {
  if (!QFileInfo(from).isDir()) return QFile::copy(from, to);
  if (!QDir().mkpath(to)) return false;
  bool copied = true;
  for (const QDirListing::DirEntry& entry :
       QDirListing(from, QDirListing::IteratorFlag::IncludeHidden)) {
    copied =
        copyPath(entry.filePath(), to + QLatin1Char('/') + entry.fileName()) &&
        copied;
  }
  return copied;
}

InfoRow line(const QString& label, const QString& value) {
  return {label, value};
}

// A local file or folder that is there.
bool isLocal(const QUrl& url) {
  return url.isLocalFile() && QFileInfo::exists(url.toLocalFile());
}

// Where path is, for the user: "Storage/Movies", not /storage/emulated/0/….
QString shownPath(const QString& path) {
  const QString storage = FileBrowser::storagePath();
  if (path == storage) return FileActions::tr("Storage");
  if (path.startsWith(storage + QLatin1Char('/'))) {
    return FileActions::tr("Storage") + path.mid(storage.size());
  }
  return path;
}

#ifdef Q_OS_ANDROID

// android.content.Intent.FLAG_ACTIVITY_NEW_TASK.
constexpr jint kNewTask = 0x10000000;

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

QJniObject javaString(const QString& text) {
  return QJniObject::fromString(text);
}

QJniObject contentResolver() {
  return context().callObjectMethod("getContentResolver",
                                    "()Landroid/content/ContentResolver;");
}

QJniObject collection(const char* class_name) {
  return QJniObject::callStaticObjectMethod(
      class_name, "getContentUri", "(Ljava/lang/String;)Landroid/net/Uri;",
      javaString(QStringLiteral("external")).object<jstring>());
}

// path's item in Android's media index, in the collection for its kind
// (createTrashRequest takes media URIs); invalid when it isn't indexed.
QJniObject mediaUri(const QString& path) {
  QJniEnvironment env;
  const QJniObject files = collection("android/provider/MediaStore$Files");
  const jclass string_class = env.findClass("java/lang/String");
  const jobjectArray projection = env->NewObjectArray(
      1, string_class, javaString(QStringLiteral("_id")).object<jstring>());
  const jobjectArray arguments =
      env->NewObjectArray(1, string_class, javaString(path).object<jstring>());
  const QJniObject cursor = contentResolver().callObjectMethod(
      "query",
      "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;"
      "[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
      files.object(), projection,
      javaString(QStringLiteral("_data=?")).object<jstring>(), arguments,
      static_cast<jstring>(nullptr));
  env->DeleteLocalRef(projection);
  env->DeleteLocalRef(arguments);
  if (!cursor.isValid()) return QJniObject();
  jlong id = -1;
  if (cursor.callMethod<jboolean>("moveToFirst")) {
    id = cursor.callMethod<jlong>("getLong", "(I)J", static_cast<jint>(0));
  }
  cursor.callMethod<void>("close");
  if (id < 0) return QJniObject();
  QJniObject base = files;
  switch (mediaKindOf(QFileInfo(path).fileName())) {
    case MediaKind::kVideo:
      base = collection("android/provider/MediaStore$Video$Media");
      break;
    case MediaKind::kAudio:
      base = collection("android/provider/MediaStore$Audio$Media");
      break;
    case MediaKind::kImage:
      base = collection("android/provider/MediaStore$Images$Media");
      break;
    case MediaKind::kNone:
      break;
  }
  return QJniObject::callStaticObjectMethod(
      "android/content/ContentUris", "withAppendedId",
      "(Landroid/net/Uri;J)Landroid/net/Uri;", base.object(), id);
}

#endif

}  // namespace

FileActions::FileActions(QObject* parent) : QObject(parent) {
  pool_.setMaxThreadCount(1);  // The default is one per core: 8 here.
  info_pool_.setMaxThreadCount(1);
  // Back from Android's trash dialog.
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) checkPendingTrash();
          });
}

FileActions::~FileActions() {
  pool_.waitForDone();  // A copy in progress posts back to this.
  info_pool_.waitForDone();
}

void FileActions::setDownloads(DownloadManager* downloads) {
  if (downloads == downloads_) return;
  downloads_ = downloads;
  emit downloadsChanged();
}

QString FileActions::clipboardText() const {
  if (clipboard_.isEmpty()) return QString();
  const QString name = fileName(clipboard_.first());
  return cut_ ? tr("“%1” to move here").arg(name)
              : tr("“%1” to copy here").arg(name);
}

void FileActions::jobStarted() {
  ++jobs_;
  setBusy(true);
}

void FileActions::jobEnded() {
  if (--jobs_ == 0) setBusy(false);
}

void FileActions::setBusy(bool busy) {
  if (busy == busy_) return;
  busy_ = busy;
  emit busyChanged();
}

void FileActions::paste(const QUrl& folder) {
  if (clipboard_.isEmpty() || busy_) return;
  const bool into_tree = documents::treeDocumentOf(folder).valid();
  const QString target = folder.toLocalFile();
  if (!into_tree && !QFileInfo(target).isDir()) return;
  const QList<QUrl> sources = clipboard_;
  bool all_local = true;
  for (const QUrl& source : sources) {
    // Not a folder into itself, or into one of its own.
    if (source.isLocalFile() && media::isAt(folder, source.toLocalFile())) {
      emit failed(tr("“%1” can't go inside itself.").arg(fileName(source)));
      return;
    }
    all_local = all_local && source.isLocalFile();
  }
  if (!all_local || into_tree) {
    pasteAcross(sources, folder);
    return;
  }
  if (cut_) {
    // A move on the same storage is a rename: at once.
    clipboard_.clear();
    emit clipboardChanged();
    for (const QUrl& source : sources) {
      const QString from = source.toLocalFile();
      if (QFileInfo(from).absolutePath() == target) continue;  // Already here.
      const QString to = freeTarget(target, QFileInfo(from).fileName());
      if (!QDir().rename(from, to)) {
        emit failed(tr("Couldn't move “%1”.").arg(fileName(source)));
        continue;
      }
      if (session_) session_->fileMoved(source, QUrl::fromLocalFile(to));
      emit moved(source, QUrl::fromLocalFile(to));
    }
    return;
  }
  // Copies can take long (a video): on the worker thread.
  jobStarted();
  pool_.start([this, sources, target] {
    QStringList failures;
    for (const QUrl& source : sources) {
      const QString from = source.toLocalFile();
      if (!copyPath(from, freeTarget(target, QFileInfo(from).fileName()))) {
        failures.append(QFileInfo(from).fileName());
      }
    }
    QMetaObject::invokeMethod(
        this,
        [this, failures] {
          jobEnded();
          if (!failures.isEmpty()) {
            emit failed(tr("Couldn't copy “%1”.")
                            .arg(failures.join(QStringLiteral("”, “"))));
          }
        },
        Qt::QueuedConnection);
  });
}

void FileActions::pasteAcross(const QList<QUrl>& sources, const QUrl& folder) {
  // Between the storage and a tree (Termux's home), or within a tree: Termux's
  // provider can't move or copy, so each file is created in the folder and
  // written from the other; a cut then deletes the first. Files only.
  const bool cut = cut_;
  if (cut) {
    clipboard_.clear();
    emit clipboardChanged();
  }
  jobStarted();
  pool_.start([this, sources, folder, cut] {
    const bool into_tree = documents::treeDocumentOf(folder).valid();
    QStringList failures;
    QList<QUrl> gone;
    for (const QUrl& source : sources) {
      const QString name = media::nameOf(source);
      if (FileBrowser::isFolder(source)) {
        failures.append(name);  // Folders stay where they are.
        continue;
      }
      const QUrl target =
          into_tree
              ? documents::create(folder, name)
              : QUrl::fromLocalFile(freeTarget(folder.toLocalFile(), name));
      if (target.isEmpty() || !documents::copyFile(source, target)) {
        if (into_tree && !target.isEmpty()) documents::remove(target);
        failures.append(name);
        continue;
      }
      if (!cut) continue;
      const bool removed = source.isLocalFile()
                               ? QFile::remove(source.toLocalFile())
                               : documents::remove(source);
      if (removed) gone.append(source);
    }
    QMetaObject::invokeMethod(
        this,
        [this, failures, gone, folder, cut] {
          jobEnded();
          for (const QUrl& source : gone) {
            if (session_ && source.isLocalFile()) session_->fileRemoved(source);
            emit removed(source);
          }
          emit pasted(folder);
          if (!failures.isEmpty()) {
            emit failed(
                (cut ? tr("Couldn't move “%1”.") : tr("Couldn't copy “%1”."))
                    .arg(failures.join(QStringLiteral("”, “"))));
          }
        },
        Qt::QueuedConnection);
  });
}

void FileActions::setSession(PlayerSession* session) {
  if (session == session_) return;
  session_ = session;
  emit sessionChanged();
}

MediaList* FileActions::listOr(MediaList* list) const {
  if (list) return list;
  return session_ ? session_->queue() : nullptr;
}

QList<FileAction> FileActions::actionsFor(const QUrl& url, int playlist_row,
                                          MediaList* in) const {
  QList<FileAction> actions;
  MediaList* playlist = listOr(in);
  const QFileInfo file(url.toLocalFile());
  const bool local = isLocal(url);
  // A content:// folder too (the file browser's Termux place).
  const bool folder =
      local ? file.isDir() : playlist_row < 0 && FileBrowser::isFolder(url);
  const bool link = url.scheme() == QLatin1String("http") ||
                    url.scheme() == QLatin1String("https");
  if (playlist_row >= 0 && playlist) {
    const auto* queue = qobject_cast<const PlayQueue*>(playlist);
    const int current = queue ? queue->currentIndex() : -1;
    if (playlist_row != current && playlist_row != current + 1) {
      actions.append(action("next", tr("Play next")));
    }
    if (playlist->reorderable() && playlist_row > 0) {
      actions.append(action("top", tr("Move to the top")));
    }
    if (playlist->reorderable() && playlist_row < playlist->count() - 1) {
      actions.append(action("bottom", tr("Move to the end")));
    }
    // Not from the device's: its files are the list.
    if (playlist->removable()) {
      actions.append(
          action("remove", tr("Remove from %1").arg(playlist->title())));
    }
    actions.append(action("addTo", tr("Add to a playlist…")));
    // A video opened from a link: saved by the Downloads tab.
    if (link && downloads_) {
      actions.append(withIcon(action("download", tr("Download")), "download"));
    }
  } else {
    actions.append(action("next", tr("Play next")));
    actions.append(action("end", tr("Add to the end of the playlist")));
    // A file or a link: which playlist, asked (PlaylistsDialog).
    if (!folder) actions.append(action("addTo", tr("Add to a playlist…")));
    if (folder) actions.append(action("alone", tr("Show this folder alone")));
    // Termux's files too (a tree document): copied by streams; its folders
    // only take a paste.
    const bool tree = documents::treeDocumentOf(url).valid();
    if (local || tree) {
      if (local || !folder) {
        actions.append(withIcon(action("cut", tr("Cut")), "cut"));
        actions.append(withIcon(action("copy", tr("Copy")), "copy"));
      }
      // Into the folder held, or the held file's folder.
      if (canPaste()) {
        actions.append(withIcon(action("paste", tr("Paste here")), "paste"));
      }
    }
  }
  actions.append(action("info", tr("Info"), "info"));
  if (!local) return actions;  // A link, or a content:// file.

  // A video known to be past the hardware decoder: to 1080p, by the
  // Conversions tab.
  if (!folder && ReduceManager::knownHeavy(url)) {
    actions.append(withIcon(action("reduce", tr("Reduce to 1080p")), "shrink"));
  }
  const QString name = file.fileName();
  actions.append(action("rename", tr("Rename"), "name"));
  actions.append(action("files", tr("Open in Files")));
  actions.append(name.startsWith(QLatin1Char('.'))
                     ? action("unhide", tr("Show again"))
                     : action("hide", tr("Hide")));
#ifdef Q_OS_ANDROID
  // Android's trash takes media files, not folders.
  if (!folder) actions.append(action("trash", tr("Move to the trash")));
#else
  actions.append(action("trash", tr("Move to the trash")));
#endif
  actions.append(action(
      "delete", tr("Delete for good"), "confirm",
      folder ? tr("Delete the folder “%1” and everything in it for good? "
                  "It can't be undone.")
                   .arg(name)
             : tr("Delete “%1” for good? It can't be undone.").arg(name),
      true));
  return actions;
}

void FileActions::requestInfo(const QUrl& url) {
  // The length the playlist knows, read here (the GUI thread's model).
  qint64 duration_ms = -1;
  PlayQueue* queue = session_ ? session_->queue() : nullptr;
  const int row = queue ? queue->indexOf(url) : -1;
  if (row >= 0) {
    duration_ms =
        queue->data(queue->index(row), MediaList::kDurationRole).toLongLong();
  }
  info_pool_.start([this, url, duration_ms] {
    const QList<InfoRow> rows = infoOf(url, duration_ms);
    QMetaObject::invokeMethod(
        this, [this, url, rows] { emit infoReady(url, rows); },
        Qt::QueuedConnection);
  });
}

QList<InfoRow> FileActions::infoOf(const QUrl& url, qint64 duration_ms) {
  QList<InfoRow> lines;
  if (!url.isLocalFile()) {  // A link, or a content:// file.
    lines.append(line(tr("Name"), media::nameOf(url)));
    lines.append(line(tr("Address"), url.toDisplayString()));
    return lines;
  }
  const QString path = url.toLocalFile();
  const QFileInfo file(path);
  lines.append(line(tr("Name"), file.fileName()));
  lines.append(line(tr("Folder"), shownPath(file.absolutePath())));
  if (!file.exists()) {
    lines.append(line(tr("State"), tr("Not found")));
    return lines;
  }
  if (file.isDir()) {
    // Counted, not listed: entryList() also sorted them all.
    int count = 0;
    for (const auto& entry :
         QDirListing(path, QDirListing::IteratorFlag::IncludeHidden)) {
      Q_UNUSED(entry);
      ++count;
    }
    lines.append(line(tr("Type"), tr("Folder")));
    lines.append(line(tr("Contents"), tr("%n item(s)", nullptr, count)));
  } else {
    const QMimeType type = QMimeDatabase().mimeTypeForFile(file);
    lines.append(line(tr("Type"), QStringLiteral("%1 (%2)").arg(type.comment(),
                                                                type.name())));
    lines.append(line(tr("Size"), QLocale().formattedDataSize(file.size())));
    if (duration_ms > 0) {
      lines.append(line(tr("Duration"), clockText(duration_ms)));
    }
  }
  lines.append(line(tr("Modified"), QLocale().toString(file.lastModified(),
                                                       QLocale::ShortFormat)));
  if (file.fileName().startsWith(QLatin1Char('.'))) {
    lines.append(line(tr("Hidden"), tr("Yes")));
  }
  lines.append(line(tr("Path"), path));
  return lines;
}

QString FileActions::fileName(const QUrl& url) const {
  return url.isLocalFile() ? QFileInfo(url.toLocalFile()).fileName()
                           : media::nameOf(url);
}

void FileActions::run(const QString& key, const QUrl& url, int playlist_row,
                      const QString& name, MediaList* playlist) {
  // What only a local file offers (actionsFor): for any other URL,
  // toLocalFile() is "", which QDir takes for the current folder.
  static const QStringList kLocalOnly{
      QStringLiteral("rename"), QStringLiteral("hide"),
      QStringLiteral("unhide"), QStringLiteral("files"),
      QStringLiteral("trash"),  QStringLiteral("delete"),
      QStringLiteral("reduce")};
  static const QStringList kFilesOnly{
      QStringLiteral("cut"), QStringLiteral("copy"), QStringLiteral("paste")};
  const bool tree = documents::treeDocumentOf(url).valid();
  if (kLocalOnly.contains(key) && !isLocal(url)) return;
  if (kFilesOnly.contains(key) && !isLocal(url) && !tree) return;
  // Writing over another app's files needs "All files access": the gallery's
  // permissions only read. Asked when an action needs it (the user's request
  // of 2026-11-16), not at start. The trash goes through Android's media
  // index and asks the user itself.
  static const QStringList kNeedsAllFiles{
      QStringLiteral("rename"), QStringLiteral("hide"),
      QStringLiteral("unhide"), QStringLiteral("paste"),
      QStringLiteral("delete")};
  if (kNeedsAllFiles.contains(key) && !tree &&
      !FileBrowser::hasAllFilesAccess()) {
    FileBrowser::openAllFilesAccess();
    emit failed(
        tr("This needs “All files access”: switch it on, then try again."));
    return;
  }
  // "Play next" moves an entry within a queue; from the history or the
  // online list it goes into the queue that plays (addNext).
  const bool in_queue = qobject_cast<PlayQueue*>(listOr(playlist)) != nullptr;
  const bool row_action =
      key == QLatin1String("top") || key == QLatin1String("bottom") ||
      key == QLatin1String("remove") ||
      (key == QLatin1String("next") && playlist_row >= 0 && in_queue);
  if (row_action) {
    listAction(key, url, playlist_row, listOr(playlist));
  } else if (key == QLatin1String("next")) {
    if (session_) session_->addNext(url);
  } else if (key == QLatin1String("addTo")) {
    emit addToRequested(url);
  } else if (key == QLatin1String("end")) {
    if (session_) session_->addPath(url);
  } else if (key == QLatin1String("cut") || key == QLatin1String("copy")) {
    clipboard_ = {url};
    cut_ = key == QLatin1String("cut");
    emit clipboardChanged();
  } else if (key == QLatin1String("paste")) {
    if (tree) {
      paste(FileBrowser::isFolder(url) ? url : documents::parentOf(url));
    } else {
      const QFileInfo held(url.toLocalFile());
      paste(held.isDir() ? url : QUrl::fromLocalFile(held.absolutePath()));
    }
  } else if (key == QLatin1String("download")) {
    if (downloads_) downloads_->download(url.toString(QUrl::FullyEncoded));
  } else if (key == QLatin1String("rename")) {
    rename(url, name);
  } else if (key == QLatin1String("hide")) {
    rename(url, QLatin1Char('.') + fileName(url));
  } else if (key == QLatin1String("unhide")) {
    QString shown = fileName(url);
    while (shown.startsWith(QLatin1Char('.'))) shown.remove(0, 1);
    rename(url, shown);
  } else if (key == QLatin1String("files")) {
    openInFiles(url);
  } else if (key == QLatin1String("trash")) {
    trash(url);
  } else if (key == QLatin1String("reduce")) {
    emit reduceRequested(url);
  } else if (key == QLatin1String("delete")) {
    deleteForGood(url);
  }
  // "info" and "alone": the menu shows info(); the browser shows the folder.
}

void FileActions::listAction(const QString& key, const QUrl& url, int row,
                             MediaList* playlist) {
  if (!playlist) return;
  // The list may have changed since the menu opened.
  if (playlist->source(row) != url) row = playlist->indexOf(url);
  if (row < 0) return;
  if (key == QLatin1String("next")) {
    const auto* queue = qobject_cast<const PlayQueue*>(playlist);
    const int current = queue ? queue->currentIndex() : -1;
    // Before the current entry, it lands where the current one was, which
    // moves up one: right after it.
    playlist->move(row, current < 0     ? 0
                        : row < current ? current
                                        : current + 1);
  } else if (key == QLatin1String("top")) {
    playlist->move(row, 0);
  } else if (key == QLatin1String("bottom")) {
    playlist->move(row, playlist->count() - 1);
  } else if (key == QLatin1String("remove")) {
    playlist->remove(row);
  }
}

void FileActions::rename(const QUrl& url, const QString& name) {
  const QString wanted = name.trimmed();
  if (wanted.isEmpty() || wanted == QLatin1String(".") ||
      wanted == QLatin1String("..") || wanted.contains(QLatin1Char('/'))) {
    emit failed(tr("“%1” can't be a name.").arg(wanted));
    return;
  }
  const QString path = url.toLocalFile();
  const QString target =
      QFileInfo(path).absolutePath() + QLatin1Char('/') + wanted;
  if (target == path) return;
  // The shared storage ignores case: "a.mp4" to "A.mp4" would find itself.
  const bool case_only = target.compare(path, Qt::CaseInsensitive) == 0;
  if (!case_only && QFileInfo::exists(target)) {
    emit failed(tr("There is already a “%1” here.").arg(wanted));
    return;
  }
  QDir dir;
  bool renamed = false;
  if (case_only) {
    const QString step = path + QStringLiteral(".renaming");
    renamed = dir.rename(path, step) && dir.rename(step, target);
    if (!renamed && QFileInfo::exists(step)) dir.rename(step, path);
  } else {
    renamed = dir.rename(path, target);
  }
  if (!renamed) {
    emit failed(tr("Couldn't rename “%1”.").arg(QFileInfo(path).fileName()));
    return;
  }
  const QUrl to = QUrl::fromLocalFile(target);
  if (session_) session_->fileMoved(url, to);
  emit moved(url, to);
}

bool FileActions::trashQuietly(const QString& path) {
#ifdef Q_OS_ANDROID
  const QJniObject item = mediaUri(path);
  if (!item.isValid()) return false;
  // An app with "All files access" may trash any item by itself.
  QJniObject values("android/content/ContentValues");
  const QJniObject one = QJniObject::callStaticObjectMethod(
      "java/lang/Integer", "valueOf", "(I)Ljava/lang/Integer;",
      static_cast<jint>(1));
  values.callMethod<void>(
      "put", "(Ljava/lang/String;Ljava/lang/Integer;)V",
      javaString(QStringLiteral("is_trashed")).object<jstring>(), one.object());
  QString error;
  const jint rows = jni::callInt(
      contentResolver(), "update",
      "(Landroid/net/Uri;Landroid/content/ContentValues;"
      "Ljava/lang/String;[Ljava/lang/String;)I",
      error, item.object(), values.object(), static_cast<jstring>(nullptr),
      static_cast<jobjectArray>(nullptr));
  const bool trashed = error.isEmpty() && rows > 0;
  qInfo("trash: %s %s", qPrintable(path),
        trashed ? "trashed"
                : qPrintable(QStringLiteral("refused (%1)")
                                 .arg(error.isEmpty() ? QStringLiteral("no row")
                                                      : error)));
  return trashed;
#else
  QString in_trash;
  const bool trashed = QFile::moveToTrash(path, &in_trash);
  // Not trusted alone: on Termux it once said nothing and left the file.
  qInfo("trash: %s -> %s (%s)", qPrintable(path), qPrintable(in_trash),
        trashed ? "moved" : "refused");
  return trashed && !QFileInfo::exists(path);
#endif
}

void FileActions::trash(const QUrl& url) {
  const QString path = url.toLocalFile();
  const QString name = QFileInfo(path).fileName();
#ifdef Q_OS_ANDROID
  const QJniObject item = mediaUri(path);
  if (!item.isValid()) {
    emit failed(tr("“%1” isn't in Android's media index, so it can't go to "
                   "the trash; it can be deleted for good.")
                    .arg(name));
    return;
  }
  // First by itself.
  if (trashQuietly(path)) {
    gone(url);
    return;
  }
  const QJniObject resolver = contentResolver();
  // Else Android asks the user (Android 11 and later); the answer isn't
  // reported back, so the file is checked when the app is back on screen.
  if (QNativeInterface::QAndroidApplication::sdkVersion() < 30) {
    emit failed(tr("Android refused to move “%1” to the trash.").arg(name));
    return;
  }
  QJniObject items("java/util/ArrayList");
  items.callMethod<jboolean>("add", "(Ljava/lang/Object;)Z", item.object());
  const QJniObject request = QJniObject::callStaticObjectMethod(
      "android/provider/MediaStore", "createTrashRequest",
      "(Landroid/content/ContentResolver;Ljava/util/Collection;Z)"
      "Landroid/app/PendingIntent;",
      resolver.object(), items.object(), static_cast<jboolean>(true));
  if (!request.isValid()) {
    emit failed(tr("Android refused to move “%1” to the trash.").arg(name));
    return;
  }
  pending_trash_.append(path);
  const QJniObject sender = request.callObjectMethod(
      "getIntentSender", "()Landroid/content/IntentSender;");
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([sender] {
    QJniEnvironment env;
    context().callMethod<void>(
        "startIntentSenderForResult",
        "(Landroid/content/IntentSender;ILandroid/content/Intent;III)V",
        sender.object(), static_cast<jint>(1), static_cast<jobject>(nullptr),
        static_cast<jint>(0), static_cast<jint>(0), static_cast<jint>(0));
    env.checkAndClearExceptions();
  });
#else
  if (trashQuietly(path)) {
    gone(url);
  } else {
    emit failed(tr("Couldn't move “%1” to the trash.").arg(name));
  }
#endif
}

void FileActions::checkPendingTrash() {
  const QStringList paths = pending_trash_;
  pending_trash_.clear();  // A "no" leaves the file: nothing more to wait for.
  for (const QString& path : paths) {
    if (!QFileInfo::exists(path)) gone(QUrl::fromLocalFile(path));
  }
}

void FileActions::deleteForGood(const QUrl& url) {
  // Off the GUI thread: a folder of thousands of files over FUSE took
  // seconds. One at a time with the copies, so never under a copy's feet.
  const QString path = url.toLocalFile();
  if (deleting_.contains(path)) return;  // Asked again while under way.
  deleting_.insert(path);
  jobStarted();
  pool_.start([this, url, path] {
    const QFileInfo file(path);
    const bool deleted =
        file.isDir() ? QDir(path).removeRecursively() : QFile::remove(path);
    QMetaObject::invokeMethod(
        this,
        [this, url, path, deleted] {
          deleting_.remove(path);
          jobEnded();
          if (deleted) {
            gone(url);
          } else {
            emit failed(
                tr("Couldn't delete “%1”.").arg(QFileInfo(path).fileName()));
          }
        },
        Qt::QueuedConnection);
  });
}

void FileActions::gone(const QUrl& url) {
  if (session_) session_->fileRemoved(url);
  emit removed(url);
}

void FileActions::openInFiles(const QUrl& url) {
  const QFileInfo file(url.toLocalFile());
  const QString folder =
      file.isDir() ? file.absoluteFilePath() : file.absolutePath();
#ifdef Q_OS_ANDROID
  // The folder as a document of the external storage provider, which the
  // system's Files app (DocumentsUI) opens.
  const QString storage = FileBrowser::storagePath();
  if (folder != storage && !folder.startsWith(storage + QLatin1Char('/'))) {
    emit failed(tr("Only folders in the phone's storage open in Files."));
    return;
  }
  const QJniObject document = QJniObject::callStaticObjectMethod(
      "android/provider/DocumentsContract", "buildDocumentUri",
      "(Ljava/lang/String;Ljava/lang/String;)Landroid/net/Uri;",
      javaString(QStringLiteral("com.android.externalstorage.documents"))
          .object<jstring>(),
      javaString(QStringLiteral("primary:") + folder.mid(storage.size() + 1))
          .object<jstring>());
  QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V",
                    javaString(QStringLiteral("android.intent.action.VIEW"))
                        .object<jstring>());
  intent.callObjectMethod(
      "setDataAndType",
      "(Landroid/net/Uri;Ljava/lang/String;)Landroid/content/Intent;",
      document.object(),
      javaString(QStringLiteral("vnd.android.document/directory"))
          .object<jstring>());
  // No read grant: the URI is the storage provider's, not the app's, and
  // Android refuses to grant what the app doesn't hold (SecurityException,
  // "UID … does not have permission to content://…primary%3ADownload", the
  // user's print of 2026-11-16). The Files app opens it by itself.
  intent.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", kNewTask);
  QString error;
  jni::call(context(), "startActivity", "(Landroid/content/Intent;)V", error,
            intent.object());
  if (error.isEmpty()) return;
  // No app takes folders that way: let the user pick one.
  QJniObject chooser = QJniObject::callStaticObjectMethod(
      "android/content/Intent", "createChooser",
      "(Landroid/content/Intent;Ljava/lang/CharSequence;)"
      "Landroid/content/Intent;",
      intent.object(), javaString(tr("Open the folder with")).object());
  chooser.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", kNewTask);
  jni::call(context(), "startActivity", "(Landroid/content/Intent;)V", error,
            chooser.object());
  if (!error.isEmpty()) {
    emit failed(tr("No app opens folders: %1").arg(error));
  }
#else
  if (!QDesktopServices::openUrl(QUrl::fromLocalFile(folder))) {
    emit failed(tr("No app opens folders here."));
  }
#endif
}

#include "moc_fileactions.cpp"  // IWYU pragma: keep

// SPDX-License-Identifier: BSD-3-Clause

#include "fileactions.h"

#include <owl/external/qt/async/thread.h>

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
#include <algorithm>
#include <array>
#include <atomic>
#include <utility>

#include "addresses.h"
#include "applogcalls.h"
#include "documents.h"
#include "emojinames.h"
#include "filebrowser.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "playqueue.h"
#include "preferences.h"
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

namespace owl::storage {

namespace {

/**
 * Privacy mode (Preferences::blurThumbs), as the GUI thread last saw it: the
 * messages are made on the worker threads too, which don't read Preferences.
 */
std::atomic<bool> names_hidden{false};

/**
 * A file's name as a message shows it: in privacy mode the emoji the app
 * shows for it (the user, 2026-12-27: "conserta a censura do título", in
 * the app too). Renaming, moving and the rest keep the real one.
 */
QString shownName(const QString& name) {
  return names_hidden.load(std::memory_order_relaxed)
             ? owl::presentation::ui::emojiName(name)
             : name;
}

FileAction action(const QString& key, const QString& text,
                  const QString& ask = QString(),
                  const QString& question = QString(), bool danger = false) {
  return {key, text, QString(), ask, question, danger};
}

FileAction withIcon(FileAction action, const char* icon) {
  action.icon = QString::fromLatin1(icon);
  return action;
}

/**
 * Where name goes in folder: name itself, or "name (2).ext", "name (3).ext"…
 * when taken.
 */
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

/** Copies a file, or a folder and all it holds. */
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

owl::presentation::ui::InfoRow line(const QString& label,
                                    const QString& value) {
  return {label, value};
}

/** A local file or folder that is there. */
bool isLocal(const QUrl& url) {
  return url.isLocalFile() && QFileInfo::exists(url.toLocalFile());
}

/** Where path is, for the user: "Storage/Movies", not /storage/emulated/0/…. */
QString shownPath(const QString& path) {
  const QString storage = FileBrowser::storagePath();
  if (path == storage) return FileActions::tr("Storage");
  if (path.startsWith(storage + QLatin1Char('/'))) {
    return FileActions::tr("Storage") + path.mid(storage.size());
  }
  return path;
}

#ifdef Q_OS_ANDROID

/** android.content.Intent.FLAG_ACTIVITY_NEW_TASK. */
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

/**
 * path's item in Android's media index, in the collection for its kind
 * (createTrashRequest takes media URIs); invalid when it isn't indexed.
 */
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
  switch (owl::media::formats::mediaKindOf(QFileInfo(path).fileName())) {
    case owl::media::formats::MediaKind::kVideo:
      base = collection("android/provider/MediaStore$Video$Media");
      break;
    case owl::media::formats::MediaKind::kAudio:
      base = collection("android/provider/MediaStore$Audio$Media");
      break;
    case owl::media::formats::MediaKind::kImage:
      base = collection("android/provider/MediaStore$Images$Media");
      break;
    case owl::media::formats::MediaKind::kNone:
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
  if (const owl::core::Preferences* prefs =
          owl::core::Preferences::instance()) {
    names_hidden = prefs->blurThumbs();
    connect(prefs, &owl::core::Preferences::blurThumbsChanged, this,
            [prefs] { names_hidden = prefs->blurThumbs(); });
  }
  // Back from Android's trash dialog.
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) checkPendingTrash();
          });
}

FileActions::~FileActions() {
  pool_.waitForDone();  // A copy in progress posts back to this.
}

void FileActions::setDownloads(owl::jobs::DownloadManager* downloads) {
  if (downloads == downloads_) return;
  downloads_ = downloads;
  emit downloadsChanged();
}

QString FileActions::clipboardText() const {
  if (clipboard_.isEmpty()) return QString();
  if (clipboard_.size() > 1) {
    const auto many = static_cast<int>(clipboard_.size());
    return cut_ ? tr("%n file(s) to move here", nullptr, many)
                : tr("%n file(s) to copy here", nullptr, many);
  }
  const QString name = shownName(fileName(clipboard_.first()));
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
    if (source.isLocalFile() &&
        owl::library::database::sources::isAt(folder, source.toLocalFile())) {
      emit failed(
          tr("“%1” can't go inside itself.").arg(shownName(fileName(source))));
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
        emit failed(tr("Couldn't move “%1”.").arg(shownName(fileName(source))));
        continue;
      }
      if (session_) session_->fileMoved(source, QUrl::fromLocalFile(to));
      emit moved(source, QUrl::fromLocalFile(to));
    }
    return;
  }
  // Copies can take long (a video): on the worker thread.
  jobStarted();
  owl::external::qt::async::start(pool_, "file copy", [this, sources, target] {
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
  owl::external::qt::async::start(
      pool_, "file paste", [this, sources, folder, cut] {
        const bool into_tree = documents::treeDocumentOf(folder).valid();
        QStringList failures;
        QList<QUrl> gone;
        for (const QUrl& source : sources) {
          const QString name = owl::library::database::sources::nameOf(source);
          if (FileBrowser::isFolder(source)) {
            failures.append(name);  // Folders stay where they are.
            continue;
          }
          const QUrl target =
              into_tree
                  ? documents::create(folder, name)
                  : QUrl::fromLocalFile(freeTarget(folder.toLocalFile(), name));
          if (target.isEmpty() || !documents::copyFile(source, target)) {
            // The target was a free name made for this copy: only ours to drop.
            if (into_tree && !target.isEmpty()) {
              documents::remove(target);
            } else if (!target.isEmpty()) {
              QFile::remove(target.toLocalFile());
            }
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
                if (session_ && source.isLocalFile())
                  session_->fileRemoved(source);
                emit removed(source);
              }
              emit pasted(folder);
              if (!failures.isEmpty()) {
                emit failed((cut ? tr("Couldn't move “%1”.")
                                 : tr("Couldn't copy “%1”."))
                                .arg(failures.join(QStringLiteral("”, “"))));
              }
            },
            Qt::QueuedConnection);
      });
}

void FileActions::setSession(owl::media::playback::PlayerSession* session) {
  if (session == session_) return;
  session_ = session;
  emit sessionChanged();
}

owl::library::MediaList* FileActions::listOr(
    owl::library::MediaList* list) const {
  if (list) return list;
  return session_ ? session_->queue() : nullptr;
}

QList<FileAction> FileActions::actionsFor(const QUrl& url, int playlist_row,
                                          owl::library::MediaList* in) const {
  QList<FileAction> actions;
  owl::library::MediaList* playlist = listOr(in);
  const QFileInfo file(url.toLocalFile());
  const bool local = isLocal(url);
  // A content:// folder too (the file browser's Termux place).
  const bool folder =
      local ? file.isDir() : playlist_row < 0 && FileBrowser::isFolder(url);
  const bool link = url.scheme() == QLatin1String("http") ||
                    url.scheme() == QLatin1String("https");
  if (playlist_row >= 0 && playlist) {
    const auto* queue =
        qobject_cast<const owl::library::playlist::PlayQueue*>(playlist);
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
  if (!folder && owl::jobs::ReduceManager::knownHeavy(url)) {
    actions.append(withIcon(action("reduce", tr("Reduce to 1080p")), "shrink"));
  }
  const QString name = file.fileName();
  const QString shown = shownName(name);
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
                   .arg(shown)
             : tr("Delete “%1” for good? It can't be undone.").arg(shown),
      true));
  return actions;
}

qint64 FileActions::durationOf(const QUrl& url) const {
  owl::library::playlist::PlayQueue* queue =
      session_ ? session_->queue() : nullptr;
  const int row = queue ? queue->indexOf(url) : -1;
  return row >= 0 ? queue
                        ->data(queue->index(row),
                               owl::library::MediaList::kDurationRole)
                        .toLongLong()
                  : -1;
}

QString FileActions::fileName(const QUrl& url) const {
  return url.isLocalFile() ? QFileInfo(url.toLocalFile()).fileName()
                           : owl::library::database::sources::nameOf(url);
}

void FileActions::run(const QString& key, const QUrl& url, int playlist_row,
                      const QString& name, owl::library::MediaList* playlist) {
  // What run() hands a key's action.
  struct Call {
    FileActions& self;
    const QString& key;
    const QUrl& url;
    int row;
    const QString& name;
    owl::library::MediaList* list;
    bool tree;
  };
  // A key of the file menu (actionsFor), what it asks of the URL and what it
  // does: a table, not a ladder of ifs (the user, 2026-12-07: "procure por
  // pilhas de if e substitua por variant com ponteiro de função ou lambda e
  // array constexpr. nao por std function que ocupa heap"). The lambdas
  // capture nothing, so each is a plain function pointer, and as a local
  // class of run() they reach FileActions' private members.
  struct KeyAction {
    QLatin1StringView key;
    // Only a local file offers it (actionsFor): for any other URL,
    // toLocalFile() is "", which QDir takes for the current folder.
    bool local_only = false;
    // A local file or a document tree's.
    bool files_only = false;
    // Writing over another app's files needs "All files access": the
    // gallery's permissions only read. Asked when an action needs it (the
    // user's request of 2026-11-16), not at start. The trash goes through
    // Android's media index and asks the user itself.
    bool all_files = false;
    void (*act)(const Call& call) = nullptr;
  };
  static constexpr auto kInList = [](const Call& c) {
    c.self.listAction(c.key, c.url, c.row, c.list);
  };
  static constexpr auto kActions = std::to_array<KeyAction>({
      // "Play next" moves an entry within a queue; from the history or the
      // online list it goes into the queue that plays (addNext).
      {.key = QLatin1StringView("next"),
       .act =
           [](const Call& c) {
             if (c.row >= 0 &&
                 qobject_cast<owl::library::playlist::PlayQueue*>(c.list)) {
               c.self.listAction(c.key, c.url, c.row, c.list);
               return;
             }
             if (c.self.session_) c.self.session_->addNext(c.url);
           }},
      {.key = QLatin1StringView("top"), .act = kInList},
      {.key = QLatin1StringView("bottom"), .act = kInList},
      {.key = QLatin1StringView("remove"), .act = kInList},
      {.key = QLatin1StringView("addTo"),
       .act = [](const Call& c) { emit c.self.addToRequested(c.url); }},
      {.key = QLatin1StringView("end"),
       .act =
           [](const Call& c) {
             if (c.self.session_) c.self.session_->addPath(c.url);
           }},
      {.key = QLatin1StringView("cut"),
       .files_only = true,
       .act =
           [](const Call& c) {
             c.self.clipboard_ = {c.url};
             c.self.cut_ = true;
             emit c.self.clipboardChanged();
           }},
      {.key = QLatin1StringView("copy"),
       .files_only = true,
       .act =
           [](const Call& c) {
             c.self.clipboard_ = {c.url};
             c.self.cut_ = false;
             emit c.self.clipboardChanged();
           }},
      {.key = QLatin1StringView("paste"),
       .files_only = true,
       .all_files = true,
       .act =
           [](const Call& c) {
             if (c.tree) {
               c.self.paste(FileBrowser::isFolder(c.url)
                                ? c.url
                                : documents::parentOf(c.url));
               return;
             }
             const QFileInfo held(c.url.toLocalFile());
             c.self.paste(held.isDir()
                              ? c.url
                              : QUrl::fromLocalFile(held.absolutePath()));
           }},
      {.key = QLatin1StringView("download"),
       .act =
           [](const Call& c) {
             if (c.self.downloads_) {
               c.self.downloads_->download(c.url.toString(QUrl::FullyEncoded));
             }
           }},
      {.key = QLatin1StringView("rename"),
       .local_only = true,
       .all_files = true,
       .act = [](const Call& c) { c.self.rename(c.url, c.name); }},
      {.key = QLatin1StringView("hide"),
       .local_only = true,
       .all_files = true,
       .act =
           [](const Call& c) {
             c.self.rename(c.url, QLatin1Char('.') + c.self.fileName(c.url));
           }},
      {.key = QLatin1StringView("unhide"),
       .local_only = true,
       .all_files = true,
       .act =
           [](const Call& c) {
             QString shown = c.self.fileName(c.url);
             while (shown.startsWith(QLatin1Char('.'))) shown.remove(0, 1);
             c.self.rename(c.url, shown);
           }},
      {.key = QLatin1StringView("files"),
       .local_only = true,
       .act = [](const Call& c) { c.self.openInFiles(c.url); }},
      {.key = QLatin1StringView("trash"),
       .local_only = true,
       .act = [](const Call& c) { c.self.trash(c.url); }},
      {.key = QLatin1StringView("reduce"),
       .local_only = true,
       .act = [](const Call& c) { emit c.self.reduceRequested(c.url); }},
      {.key = QLatin1StringView("delete"),
       .local_only = true,
       .all_files = true,
       .act = [](const Call& c) { c.self.deleteForGood(c.url); }},
  });
  const auto found = std::ranges::find_if(
      kActions, [&key](const KeyAction& action) { return key == action.key; });
  // "info" and "alone": the menu shows info(); the browser shows the folder.
  if (found == kActions.end()) return;
  const bool tree = documents::treeDocumentOf(url).valid();
  if (found->local_only && !isLocal(url)) return;
  if (found->files_only && !isLocal(url) && !tree) return;
  if (found->all_files && !tree && !FileBrowser::hasAllFilesAccess()) {
    FileBrowser::openAllFilesAccess();
    emit failed(
        tr("This needs “All files access”: switch it on, then try again."));
    return;
  }
  found->act({.self = *this,
              .key = key,
              .url = url,
              .row = playlist_row,
              .name = name,
              .list = listOr(playlist),
              .tree = tree});
}

void FileActions::listAction(const QString& key, const QUrl& url, int row,
                             owl::library::MediaList* playlist) {
  if (!playlist) return;
  // The list may have changed since the menu opened.
  if (playlist->source(row) != url) row = playlist->indexOf(url);
  if (row < 0) return;
  // What each key does to the entry (a table, as run()'s).
  struct RowAction {
    QLatin1StringView key;
    void (*act)(owl::library::MediaList& list, int row);
  };
  static constexpr auto kRowActions = std::to_array<RowAction>({
      {QLatin1StringView("next"),
       [](owl::library::MediaList& list, int row) {
         const auto* queue =
             qobject_cast<const owl::library::playlist::PlayQueue*>(&list);
         const int current = queue ? queue->currentIndex() : -1;
         // Before the current entry, it lands where the current one was,
         // which moves up one: right after it.
         list.move(row, current < 0     ? 0
                        : row < current ? current
                                        : current + 1);
       }},
      {QLatin1StringView("top"),
       [](owl::library::MediaList& list, int row) { list.move(row, 0); }},
      {QLatin1StringView("bottom"),
       [](owl::library::MediaList& list, int row) {
         list.move(row, list.count() - 1);
       }},
      {QLatin1StringView("remove"),
       [](owl::library::MediaList& list, int row) { list.remove(row); }},
  });
  const auto found = std::ranges::find_if(
      kRowActions,
      [&key](const RowAction& action) { return key == action.key; });
  if (found != kRowActions.end()) found->act(*playlist, row);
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
    emit failed(
        tr("Couldn't rename “%1”.").arg(shownName(QFileInfo(path).fileName())));
    return;
  }
  const QUrl to = QUrl::fromLocalFile(target);
  if (session_) session_->fileMoved(url, to);
  emit moved(url, to);
}

bool FileActions::trashQuietly(const QString& path) {
#ifdef Q_OS_ANDROID
  QJniObject item = mediaUri(path);
  if (!item.isValid()) {
    // Not in Android's index, which its trash works on: read in first.
    const bool found = QJniObject::callStaticMethod<jboolean>(
        OWL_JNI_CLASS("MediaScan"), "index",
        "(Landroid/content/Context;Ljava/lang/String;)Z", context().object(),
        javaString(path).object<jstring>());
    item = mediaUri(path);
    owl::core::applog::info(
        owl::core::applog::kStorage, "trash: {} wasn't in the media index, {}",
        path, found && item.isValid() ? "now it is" : "and Android won't");
    if (!item.isValid()) return false;
  }
  // An app with "All files access" may trash any item by itself.
  QJniObject values("android/content/ContentValues");
  const QJniObject one = QJniObject::callStaticObjectMethod(
      "java/lang/Integer", "valueOf", "(I)Ljava/lang/Integer;",
      static_cast<jint>(1));
  values.callMethod<void>(
      "put", "(Ljava/lang/String;Ljava/lang/Integer;)V",
      javaString(QStringLiteral("is_trashed")).object<jstring>(), one.object());
  QString error;
  const jint rows = owl::android::jni::callInt(
      contentResolver(), "update",
      "(Landroid/net/Uri;Landroid/content/ContentValues;"
      "Ljava/lang/String;[Ljava/lang/String;)I",
      error, item.object(), values.object(), static_cast<jstring>(nullptr),
      static_cast<jobjectArray>(nullptr));
  const bool trashed = error.isEmpty() && rows > 0;
  owl::core::applog::info(
      owl::core::applog::kStorage, "trash: {} {}", path,
      trashed ? QStringLiteral("trashed")
              : QStringLiteral("refused (%1)")
                    .arg(error.isEmpty() ? QStringLiteral("no row") : error));
  return trashed;
#else
  QString in_trash;
  const bool trashed = QFile::moveToTrash(path, &in_trash);
  // Not trusted alone: on Termux it once said nothing and left the file.
  owl::core::applog::info(owl::core::applog::kStorage, "trash: {} -> {} ({})",
                          path, in_trash, trashed ? "moved" : "refused");
  return trashed && !QFileInfo::exists(path);
#endif
}

QString FileActions::named(const QStringList& names) {
  if (names.size() == 1) return tr("“%1”").arg(shownName(names.front()));
  return tr("%n file(s)", nullptr, static_cast<int>(names.size()));
}

void FileActions::trashMany(const QList<QUrl>& sources) {
  // Off the GUI thread: Android's media index is asked for each.
  jobStarted();
  owl::external::qt::async::start(pool_, "file trash", [this, sources] {
    QList<QUrl> trashed;
    QStringList refused;
    for (const QUrl& source : sources) {
      const QString path = source.toLocalFile();
      if (trashQuietly(path)) {
        trashed.append(source);
      } else {
        refused.append(path);
      }
    }
    QMetaObject::invokeMethod(
        this,
        [this, trashed, refused] {
          jobEnded();
          for (const QUrl& source : trashed) gone(source);
          if (!refused.isEmpty()) askToTrash(refused);
        },
        Qt::QueuedConnection);
  });
}

void FileActions::askToTrash(const QStringList& paths) {
  QStringList unknown;
  const auto name = [](const QString& path) {
    return QFileInfo(path).fileName();
  };
#ifdef Q_OS_ANDROID
  // Android asks the user (Android 11 and later), once for them all; the
  // answer isn't reported back, so the files are checked when the app is back
  // on screen.
  QJniObject items("java/util/ArrayList");
  QStringList asked;
  for (const QString& path : paths) {
    const QJniObject item = mediaUri(path);
    if (!item.isValid()) {
      unknown.append(name(path));
      continue;
    }
    items.callMethod<jboolean>("add", "(Ljava/lang/Object;)Z", item.object());
    asked.append(path);
  }
  if (!asked.isEmpty()) {
    const QJniObject request = QJniObject::callStaticObjectMethod(
        "android/provider/MediaStore", "createTrashRequest",
        "(Landroid/content/ContentResolver;Ljava/util/Collection;Z)"
        "Landroid/app/PendingIntent;",
        contentResolver().object(), items.object(),
        static_cast<jboolean>(true));
    if (request.isValid()) {
      pending_trash_.append(asked);
      const QJniObject sender = request.callObjectMethod(
          "getIntentSender", "()Landroid/content/IntentSender;");
      QNativeInterface::QAndroidApplication::runOnAndroidMainThread([sender] {
        QJniEnvironment env;
        context().callMethod<void>(
            "startIntentSenderForResult",
            "(Landroid/content/IntentSender;ILandroid/content/Intent;III)V",
            sender.object(), static_cast<jint>(1),
            static_cast<jobject>(nullptr), static_cast<jint>(0),
            static_cast<jint>(0), static_cast<jint>(0));
        env.checkAndClearExceptions();
      });
    } else {
      QStringList names;
      for (const QString& path : asked) names.append(name(path));
      emit failed(
          tr("Android refused to move %1 to the trash.").arg(named(names)));
    }
  }
  if (!unknown.isEmpty()) {
    emit failed(tr("Not in Android's media index, so not in the trash: %1. "
                   "Deleting for good works.")
                    .arg(named(unknown)));
  }
#else
  for (const QString& path : paths) unknown.append(name(path));
  emit failed(tr("Couldn't move %1 to the trash.").arg(named(unknown)));
#endif
}

void FileActions::hideMany(const QList<QUrl>& sources) {
  jobStarted();
  owl::external::qt::async::start(pool_, "file hide", [this, sources] {
    QList<std::pair<QUrl, QUrl>> hidden;
    QStringList failures;
    for (const QUrl& source : sources) {
      const QFileInfo file(source.toLocalFile());
      if (file.fileName().startsWith(QLatin1Char('.'))) continue;
      const QString to =
          freeTarget(file.absolutePath(), QLatin1Char('.') + file.fileName());
      if (QDir().rename(file.absoluteFilePath(), to)) {
        hidden.append({source, QUrl::fromLocalFile(to)});
      } else {
        failures.append(file.fileName());
      }
    }
    QMetaObject::invokeMethod(
        this,
        [this, hidden, failures] {
          jobEnded();
          for (const auto& [from, to] : hidden) {
            if (session_) session_->fileMoved(from, to);
            emit moved(from, to);
          }
          if (!failures.isEmpty()) {
            emit failed(tr("Couldn't hide %1.").arg(named(failures)));
          }
        },
        Qt::QueuedConnection);
  });
}

QList<FileAction> FileActions::actionsForMany(
    const QList<QUrl>& sources) const {
  if (sources.isEmpty()) return {};
  QList<FileAction> actions;
  actions.append(
      withIcon(action("addTo", tr("Add to a playlist…")), "playlist"));
  if (!std::ranges::all_of(sources, &QUrl::isLocalFile)) {
    actions.append(action("end", tr("Add to the end of the playlist")));
    return actions;
  }
  actions.append(withIcon(action("copy", tr("Copy")), "copy"));
  actions.append(withIcon(action("cut", tr("Cut")), "cut"));
  // Asked, unlike one file's: "Select all" can tick the whole gallery.
  actions.append(withIcon(action("trash", tr("Move to the trash"), "confirm",
                                 tr("Move %n file(s) to the trash?", nullptr,
                                    static_cast<int>(sources.size()))),
                          "trash"));
  actions.append(action("end", tr("Add to the end of the playlist")));
  actions.append(action("hide", tr("Hide")));
  actions.append(action("delete", tr("Delete for good"), "confirm",
                        tr("Delete %n file(s) for good? It can't be undone.",
                           nullptr, static_cast<int>(sources.size())),
                        true));
  return actions;
}

void FileActions::runMany(const QString& key, const QList<QUrl>& sources) {
  // As run()'s table, for a list: what each key asks and does.
  struct ManyAction {
    QLatin1StringView key;
    bool local_only = false;
    bool all_files = false;
    void (*act)(FileActions& self, const QList<QUrl>& sources) = nullptr;
  };
  static constexpr auto kKeep = [](FileActions& self,
                                   const QList<QUrl>& sources, bool cut) {
    self.clipboard_ = sources;
    self.cut_ = cut;
    emit self.clipboardChanged();
  };
  static constexpr auto kActions = std::to_array<ManyAction>({
      {.key = QLatin1StringView("addTo"),
       .act =
           [](FileActions& self, const QList<QUrl>& all) {
             emit self.addManyToRequested(all);
           }},
      {.key = QLatin1StringView("end"),
       .act =
           [](FileActions& self, const QList<QUrl>& all) {
             // One insert and one save, for thousands too.
             if (self.session_) self.session_->add(all);
           }},
      {.key = QLatin1StringView("copy"),
       .local_only = true,
       .act = [](FileActions& self,
                 const QList<QUrl>& all) { kKeep(self, all, false); }},
      {.key = QLatin1StringView("cut"),
       .local_only = true,
       .act = [](FileActions& self,
                 const QList<QUrl>& all) { kKeep(self, all, true); }},
      {.key = QLatin1StringView("hide"),
       .local_only = true,
       .all_files = true,
       .act = [](FileActions& self,
                 const QList<QUrl>& all) { self.hideMany(all); }},
      {.key = QLatin1StringView("trash"),
       .local_only = true,
       .act = [](FileActions& self,
                 const QList<QUrl>& all) { self.trashMany(all); }},
      {.key = QLatin1StringView("delete"),
       .local_only = true,
       .all_files = true,
       .act = [](FileActions& self,
                 const QList<QUrl>& all) { self.deleteMany(all); }},
  });
  const auto found = std::ranges::find_if(
      kActions, [&key](const ManyAction& one) { return key == one.key; });
  if (found == kActions.end()) return;
  QList<QUrl> there = sources;
  if (found->local_only) {
    there.removeIf([](const QUrl& source) { return !isLocal(source); });
  }
  if (there.isEmpty()) return;
  if (found->all_files && !FileBrowser::hasAllFilesAccess()) {
    FileBrowser::openAllFilesAccess();
    emit failed(
        tr("This needs “All files access”: switch it on, then try again."));
    return;
  }
  found->act(*this, there);
}

void FileActions::checkPendingTrash() {
  const QStringList paths = pending_trash_;
  pending_trash_.clear();  // A "no" leaves the file: nothing more to wait for.
  for (const QString& path : paths) {
    if (!QFileInfo::exists(path)) gone(QUrl::fromLocalFile(path));
  }
}

void FileActions::deleteMany(const QList<QUrl>& sources) {
  // Off the GUI thread: a folder of thousands of files over FUSE took
  // seconds. One at a time with the copies, so never under a copy's feet.
  QList<QUrl> going;
  for (const QUrl& source : sources) {
    const QString path = source.toLocalFile();
    if (deleting_.contains(path)) continue;  // Asked again while under way.
    deleting_.insert(path);
    going.append(source);
  }
  if (going.isEmpty()) return;
  jobStarted();
  owl::external::qt::async::start(pool_, "file delete", [this, going] {
    QList<QUrl> deleted;
    QStringList failures;
    for (const QUrl& source : going) {
      const QFileInfo file(source.toLocalFile());
      if (file.isDir() ? QDir(file.filePath()).removeRecursively()
                       : QFile::remove(file.filePath())) {
        deleted.append(source);
      } else {
        failures.append(file.fileName());
      }
    }
    QMetaObject::invokeMethod(
        this,
        [this, going, deleted, failures] {
          for (const QUrl& source : going) {
            deleting_.remove(source.toLocalFile());
          }
          jobEnded();
          for (const QUrl& source : deleted) gone(source);
          if (!failures.isEmpty()) {
            emit failed(tr("Couldn't delete %1.").arg(named(failures)));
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
      javaString(QStringLiteral(OWL_STORAGE_AUTHORITY)).object<jstring>(),
      javaString(QStringLiteral(OWL_STORAGE_PRIMARY) +
                 folder.mid(storage.size() + 1))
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
  owl::android::jni::call(context(), "startActivity",
                          "(Landroid/content/Intent;)V", error,
                          intent.object());
  if (error.isEmpty()) return;
  // No app takes folders that way: let the user pick one.
  QJniObject chooser = QJniObject::callStaticObjectMethod(
      "android/content/Intent", "createChooser",
      "(Landroid/content/Intent;Ljava/lang/CharSequence;)"
      "Landroid/content/Intent;",
      intent.object(), javaString(tr("Open the folder with")).object());
  chooser.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", kNewTask);
  owl::android::jni::call(context(), "startActivity",
                          "(Landroid/content/Intent;)V", error,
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

}  // namespace owl::storage

#include "moc_fileactions.cpp"  // IWYU pragma: keep

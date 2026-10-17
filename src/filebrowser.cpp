// SPDX-License-Identifier: BSD-3-Clause

#include "filebrowser.h"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <utility>

#include "mediakind.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace {

QString kindName(MediaKind kind) {
  switch (kind) {
    case MediaKind::kVideo:
      return QStringLiteral("video");
    case MediaKind::kAudio:
      return QStringLiteral("audio");
    case MediaKind::kImage:
      return QStringLiteral("image");
    case MediaKind::kNone:
      break;
  }
  return QString();
}

// The phone's shared storage (/storage/emulated/0): Android's, or in Termux the
// folder that holds the Movies one (Termux's XDG user dirs put it there). On a
// desktop, the home folder, wherever its Videos folder is.
QString sharedStorage() {
#ifdef Q_OS_ANDROID
  const QJniObject dir = QJniObject::callStaticObjectMethod(
      "android/os/Environment", "getExternalStorageDirectory",
      "()Ljava/io/File;");
  if (dir.isValid()) {
    return dir.callObjectMethod("getAbsolutePath", "()Ljava/lang/String;")
        .toString();
  }
#endif
  const QFileInfo movies(
      QStandardPaths::writableLocation(QStandardPaths::MoviesLocation));
  return movies.isDir() &&
                 movies.absolutePath().startsWith(QLatin1String("/storage/"))
             ? movies.absolutePath()
             : QDir::homePath();
}

// The folders offered above the list after the storage, those that exist.
QStringList usualFolders(const QString& storage) {
  QStringList paths;
#ifndef Q_OS_ANDROID
  // The XDG user dirs, named in the user's language (Vídeos, Downloads…).
  for (const QStandardPaths::StandardLocation location :
       {QStandardPaths::MoviesLocation, QStandardPaths::MusicLocation,
        QStandardPaths::DownloadLocation, QStandardPaths::PicturesLocation}) {
    paths.append(QDir::cleanPath(QStandardPaths::writableLocation(location)));
  }
#endif
  for (const char* name : {"Movies", "Music", "Download", "DCIM", "Pictures"}) {
    paths.append(storage + QLatin1Char('/') + QLatin1String(name));
  }
#ifndef Q_OS_ANDROID
  // Other disks and USB sticks, as the desktop mounts them. Not in Termux,
  // whose storage is the phone's: Android has its own mounts in /mnt.
  const bool desktop = storage == QDir::homePath();
  for (const QStorageInfo& volume :
       desktop ? QStorageInfo::mountedVolumes() : QList<QStorageInfo>()) {
    const QString root = volume.rootPath();
    // Images and memory (squashfs, tmpfs) hold no one's videos.
    const QByteArray type = volume.fileSystemType();
    if (volume.isReady() && type != "squashfs" && type != "tmpfs" &&
        (root.startsWith(QLatin1String("/run/media/")) ||
         root.startsWith(QLatin1String("/media/")) ||
         root.startsWith(QLatin1String("/mnt/")))) {
      paths.append(root);
    }
  }
#endif
  QStringList found;
  for (const QString& path : std::as_const(paths)) {
    if (path != storage && !found.contains(path) && QFileInfo(path).isDir()) {
      found.append(path);
    }
  }
  return found;
}

bool allFilesAccess() {
#ifdef Q_OS_ANDROID
  return QJniObject::callStaticMethod<jboolean>("android/os/Environment",
                                                "isExternalStorageManager");
#else
  return true;
#endif
}

}  // namespace

QString FileBrowser::storagePath() { return QDir::cleanPath(sharedStorage()); }

FileBrowser::FileBrowser(QObject* parent) : QFileSystemModel(parent) {
  settings_.beginGroup("browser");
  // Folders, and only the files the app opens: the others are hidden, not
  // greyed out.
  setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);
  setNameFilters(mediaNameFilters());
  setNameFilterDisables(false);

  storage_ = storagePath();
  QVariantList places{QVariantMap{{"name", storageName()}, {"path", storage_}}};
  for (const QString& path : usualFolders(storage_)) {
    const QString name = QFileInfo(path).fileName();
    places.append(
        QVariantMap{{"name", name.isEmpty() ? path : name}, {"path", path}});
  }
  places_ = places;

  sortBy(SortKey(settings_.value("sort", ByName).toInt()),
         settings_.value("ascending", true).toBool());
  setShowHidden(settings_.value("showHidden", false).toBool());

  const QString saved = settings_.value("folder").toString();
  folder_ = !saved.isEmpty() && QFileInfo(saved).isDir() ? saved : storage_;
  has_access_ = allFilesAccess();
  showFolder();
  connect(&thumbnailer_, &Thumbnailer::ready, this,
          [this](const QUrl& source, const QString& file) {
            if (file.isEmpty()) return;
            const QModelIndex row = index(source.toLocalFile());
            if (row.isValid()) emit dataChanged(row, row, {kThumbnailRole});
          });
  // Back from Settings, where the user may have granted the access.
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) checkAccess();
          });
}

int FileBrowser::columnCount(const QModelIndex& parent) const {
  Q_UNUSED(parent)
  return 1;
}

QVariant FileBrowser::data(const QModelIndex& index, int role) const {
  switch (role) {
    case kKindRole:
      return isDir(index) ? QStringLiteral("folder")
                          : kindName(mediaKindOf(fileName(index)));
    case kUrlRole:
      return QUrl::fromLocalFile(filePath(index));
    case kThumbnailRole: {
      if (isDir(index)) return QUrl();
      const QUrl url = QUrl::fromLocalFile(filePath(index));
      const QString file = Thumbnailer::fileFor(url);
      if (QFileInfo::exists(file)) return QUrl::fromLocalFile(file);
      if (!asked_.contains(url)) {
        asked_.insert(url);
        thumbnailer_.request(url);
      }
      return QUrl();
    }
    default:
      return QFileSystemModel::data(index, role);
  }
}

QHash<int, QByteArray> FileBrowser::roleNames() const {
  QHash<int, QByteArray> names = QFileSystemModel::roleNames();
  names.insert(kKindRole, "kind");
  names.insert(kUrlRole, "url");
  names.insert(kThumbnailRole, "thumbnail");
  return names;
}

QString FileBrowser::storageName() const {
  return storage_ == QDir::homePath() ? tr("Home") : tr("Storage");
}

QString FileBrowser::folderName() const {
  if (folder_ == storage_) return storageName();
  return QDir(folder_).isRoot() ? folder_ : QFileInfo(folder_).fileName();
}

bool FileBrowser::canGoUp() const {
  if (QDir(folder_).isRoot()) return false;
  // Above the phone's storage, Android lets apps read nothing
  // (/storage/emulated; Termux too). On a desktop the storage is the home
  // folder, and the disks are above it.
  return folder_ != storage_ || storage_ == QDir::homePath();
}

void FileBrowser::openFolder(const QString& path) {
  if (!QFileInfo(path).isDir()) return;
  folder_ = QDir::cleanPath(path);
  settings_.setValue("folder", folder_);
  showFolder();
}

void FileBrowser::openFolderAt(const QModelIndex& index) {
  if (isDir(index)) openFolder(filePath(index));
}

void FileBrowser::openFolderUrl(const QUrl& folder) {
  openFolder(folder.toLocalFile());
}

void FileBrowser::goUp() {
  if (canGoUp()) openFolder(QFileInfo(folder_).absolutePath());
}

void FileBrowser::setShowHidden(bool show) {
  if (show == show_hidden_) return;
  show_hidden_ = show;
  settings_.setValue("showHidden", show_hidden_);
  QDir::Filters filters = QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot;
  if (show_hidden_) filters |= QDir::Hidden;
  setFilter(filters);
  emit showHiddenChanged();
}

void FileBrowser::pathMoved(const QUrl& from, const QUrl& to) {
  const QString old_path = from.toLocalFile();
  if (folder_ == old_path || folder_.startsWith(old_path + QLatin1Char('/'))) {
    openFolder(to.toLocalFile() + folder_.mid(old_path.size()));
  }
}

void FileBrowser::pathRemoved(const QUrl& url) {
  QString folder = folder_;
  while (!QFileInfo(folder).isDir() && folder != storage_ &&
         folder.startsWith(storage_)) {
    folder = QFileInfo(folder).absolutePath();
  }
  Q_UNUSED(url)  // Whatever went, the nearest folder left is shown.
  if (folder != folder_)
    openFolder(QFileInfo(folder).isDir() ? folder : storage_);
}

void FileBrowser::setSearch(const QString& search) {
  const QString text = search.trimmed();
  if (text == search_) return;
  search_ = text;
  emit searchChanged();
  if (search_.isEmpty()) {
    setNameFilters(mediaNameFilters());
    return;
  }
  // The media patterns ("*.mp4") with the text before the extension
  // ("*clip*.mp4"); its wildcard characters taken literally.
  QString literal;
  for (const QChar c : search_) {
    if (c == u'*' || c == u'?' || c == u'[' || c == u']') {
      literal += u'[' + QString(c) + u']';
    } else {
      literal += c;
    }
  }
  QStringList filters;
  for (const QString& pattern : mediaNameFilters()) {
    filters.append(pattern.startsWith(u'*')
                       ? u'*' + literal + u'*' + pattern.mid(1)
                       : u'*' + literal + u'*' + pattern);
  }
  setNameFilters(filters);
}

void FileBrowser::sortBy(SortKey key, bool ascending) {
  // QFileSystemModel's columns: 0 name, 1 size, 2 type, 3 date modified. It
  // puts folders first when sorting by name or size.
  const int column = key == BySize   ? 1
                     : key == ByType ? 2
                     : key == ByDate ? 3
                                     : 0;
  sort(column, ascending ? Qt::AscendingOrder : Qt::DescendingOrder);
  settings_.setValue("sort", int(key));
  settings_.setValue("ascending", ascending);
}

void FileBrowser::requestAccess() {
#ifdef Q_OS_ANDROID
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
    QJniEnvironment env;
    const QJniObject activity(
        QNativeInterface::QAndroidApplication::context().object());
    const QString package =
        activity.callObjectMethod("getPackageName", "()Ljava/lang/String;")
            .toString();
    const QJniObject uri = QJniObject::callStaticObjectMethod(
        "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
        QJniObject::fromString(QStringLiteral("package:") + package)
            .object<jstring>());
    // Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION: this app's
    // "All files access" switch.
    const QJniObject intent(
        "android/content/Intent", "(Ljava/lang/String;Landroid/net/Uri;)V",
        QJniObject::fromString(
            QStringLiteral(
                "android.settings.MANAGE_APP_ALL_FILES_ACCESS_PERMISSION"))
            .object<jstring>(),
        uri.object());
    activity.callMethod<void>("startActivity", "(Landroid/content/Intent;)V",
                              intent.object());
    env.checkAndClearExceptions();
  });
#endif
}

void FileBrowser::showFolder() {
  if (!has_access_) return;
  root_index_ = setRootPath(folder_);
  emit folderChanged();
}

void FileBrowser::checkAccess() {
  const bool access = allFilesAccess();
  if (access == has_access_) return;
  has_access_ = access;
  emit hasAccessChanged();
  showFolder();
}

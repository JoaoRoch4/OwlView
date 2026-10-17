// SPDX-License-Identifier: BSD-3-Clause

#include "filebrowser.h"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>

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

// The phone's shared storage (/storage/emulated/0); elsewhere the folder that
// holds the Movies one (Termux's XDG user dirs put it in that storage too),
// or the home folder.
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
  return movies.isDir() ? movies.absolutePath() : QDir::homePath();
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
  QVariantList places{QVariantMap{{"name", tr("Storage")}, {"path", storage_}}};
  for (const char* name : {"Movies", "Music", "Download", "DCIM", "Pictures"}) {
    const QString path = storage_ + QLatin1Char('/') + QLatin1String(name);
    if (QFileInfo(path).isDir()) {
      places.append(QVariantMap{{"name", QLatin1String(name)}, {"path", path}});
    }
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

QString FileBrowser::folderName() const {
  return folder_ == storage_ ? tr("Storage") : QFileInfo(folder_).fileName();
}

bool FileBrowser::canGoUp() const {
  // Above the storage, Android lets apps read nothing (/storage/emulated).
  return folder_ != storage_ && !QDir(folder_).isRoot();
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

// SPDX-License-Identifier: BSD-3-Clause

#include "filebrowser.h"

#include <owl/external/qt/async/thread.h>

#include <QDateTime>
#include <QDir>
#include <QDirListing>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaObject>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QStringList>
#include <QTimeZone>
#include <algorithm>
#include <optional>
#include <utility>

#include "addresses.h"
#include "appexit.h"
#include "applogcalls.h"
#include "owl/external/qt/core/naturalorder.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace owl::storage {

namespace {

namespace qcore = owl::external::qt::core;

using documents::TreeDocument;
using documents::treeDocumentOf;
using documents::treeDocumentUrl;
using Node = FileBrowser::Node;

/**
 * Termux's documents provider; its document ids are absolute paths, its root
 * Termux's home.
 */
constexpr char kTermuxAuthority[] = OWL_TERMUX_AUTHORITY;
constexpr char kTermuxHome[] = OWL_TERMUX_HOME;
/** DocumentsContract.Document.MIME_TYPE_DIR. */
constexpr char kFolderType[] = "vnd.android.document/directory";
/** A folder the watcher saw change is listed once it settles. */
constexpr int kChangeDelayMs = 300;

/**
 * The phone's shared storage (/storage/emulated/0); elsewhere the folder that
 * holds the Movies one (Termux's XDG user dirs put it in that storage too),
 * or the home folder.
 */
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

/** Whether the storage's videos, music and pictures can be listed (below). */
bool mediaAccess();

/** Whether path is folder or inside it. */
bool isUnder(const QString& path, const QString& folder) {
  return path == folder || path.startsWith(folder + QLatin1Char('/'));
}

/**
 * A local folder's folders and media files (hidden ones too: the view
 * filters), each folder with how many media files it holds.
 */
QList<Node> listLocal(const QString& folder) {
  QList<Node> nodes;
  using Flag = QDirListing::IteratorFlag;
  for (const QDirListing::DirEntry& entry :
       QDirListing(folder, Flag::ExcludeOther | Flag::IncludeHidden)) {
    Node node;
    node.name = entry.fileName();
    node.url = QUrl::fromLocalFile(entry.filePath());
    node.folder = entry.isDir();
    if (node.folder) {
      node.count = 0;
      for (const QDirListing::DirEntry& inner :
           QDirListing(entry.filePath(), Flag::FilesOnly)) {
        if (owl::media::formats::mediaKindOf(inner.fileName()) !=
            owl::media::formats::MediaKind::kNone) {
          ++node.count;
        }
      }
    } else {
      node.kind = owl::media::formats::mediaKindOf(node.name);
      if (node.kind == owl::media::formats::MediaKind::kNone) continue;
      node.size = entry.size();
    }
    node.modified = entry.lastModified(QTimeZone::UTC).toMSecsSinceEpoch();
    nodes.append(node);
  }
  return nodes;
}

#ifdef Q_OS_ANDROID

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

/**
 * Whether the storage's videos, music and pictures can be listed: the
 * gallery's permissions (asked at start, AppAccess.kt) or "All files
 * access". With the first, Android's storage shows the media files only,
 * which is what the browser lists anyway.
 */
bool mediaAccess() {
  return QJniObject::callStaticMethod<jboolean>(
      OWL_JNI_CLASS("AppAccess"), "hasMediaAccess",
      "(Landroid/content/Context;)Z", context().object());
}

QJniObject resolver() {
  return context().callObjectMethod("getContentResolver",
                                    "()Landroid/content/ContentResolver;");
}

QJniObject uriOf(const QUrl& url) {
  return QJniObject::callStaticObjectMethod(
      "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
      QJniObject::fromString(url.toString(QUrl::FullyEncoded))
          .object<jstring>());
}

/**
 * A content:// tree document's folders and media files, in one query of its
 * provider; nullopt when it fails (the grant gone, the provider missing).
 */
std::optional<QList<Node>> listContent(const QUrl& folder) {
  const TreeDocument at = treeDocumentOf(folder);
  if (!at.valid()) return std::nullopt;
  QJniEnvironment env;
  const QJniObject children = QJniObject::callStaticObjectMethod(
      "android/provider/DocumentsContract", "buildChildDocumentsUriUsingTree",
      "(Landroid/net/Uri;Ljava/lang/String;)Landroid/net/Uri;",
      uriOf(folder).object(),
      QJniObject::fromString(at.document).object<jstring>());
  if (env.checkAndClearExceptions() || !children.isValid()) {
    return std::nullopt;
  }
  // DocumentsContract.Document's COLUMN_DOCUMENT_ID, COLUMN_DISPLAY_NAME,
  // COLUMN_MIME_TYPE, COLUMN_SIZE and COLUMN_LAST_MODIFIED.
  const QStringList names{QStringLiteral("document_id"),
                          QStringLiteral("_display_name"),
                          QStringLiteral("mime_type"), QStringLiteral("_size"),
                          QStringLiteral("last_modified")};
  const jobjectArray columns =
      env->NewObjectArray(static_cast<jsize>(names.size()),
                          env.findClass("java/lang/String"), nullptr);
  for (jsize i = 0; i < names.size(); ++i) {
    env->SetObjectArrayElement(
        columns, i, QJniObject::fromString(names.at(i)).object<jstring>());
  }
  const QJniObject cursor = resolver().callObjectMethod(
      "query",
      "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;"
      "[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
      children.object(), columns, static_cast<jstring>(nullptr),
      static_cast<jobjectArray>(nullptr), static_cast<jstring>(nullptr));
  env->DeleteLocalRef(columns);
  if (env.checkAndClearExceptions() || !cursor.isValid()) return std::nullopt;

  const auto text = [&cursor](jint column) {
    return cursor.callObjectMethod("getString", "(I)Ljava/lang/String;", column)
        .toString();
  };
  const auto number = [&cursor](jint column) -> qint64 {
    if (cursor.callMethod<jboolean>("isNull", "(I)Z", column)) return -1;
    return cursor.callMethod<jlong>("getLong", "(I)J", column);
  };
  QList<Node> nodes;
  while (cursor.callMethod<jboolean>("moveToNext")) {
    Node node;
    node.name = text(1);
    const QString type = text(2);
    node.folder = type == QLatin1String(kFolderType);
    if (!node.folder) {
      // Some providers only say application/octet-stream.
      node.kind = owl::media::formats::mediaKindOfType(type);
      if (node.kind == owl::media::formats::MediaKind::kNone) {
        node.kind = owl::media::formats::mediaKindOf(node.name);
      }
      if (node.kind == owl::media::formats::MediaKind::kNone) continue;
      node.size = number(3);
    }
    node.modified = number(4);
    node.url = treeDocumentUrl(at.authority, at.tree, text(0));
    nodes.append(node);
  }
  cursor.callMethod<void>("close");
  if (env.checkAndClearExceptions()) return std::nullopt;
  return nodes;
}

/**
 * Termux's home as a tree document, if Android's folder picker granted it
 * for good; empty otherwise.
 */
QUrl termuxTree() {
  QJniEnvironment env;
  const QJniObject grants = resolver().callObjectMethod(
      "getPersistedUriPermissions", "()Ljava/util/List;");
  if (env.checkAndClearExceptions() || !grants.isValid()) return QUrl();
  const jint count = grants.callMethod<jint>("size");
  for (jint i = 0; i < count; ++i) {
    const QJniObject grant =
        grants.callObjectMethod("get", "(I)Ljava/lang/Object;", i);
    if (!grant.isValid() || !grant.callMethod<jboolean>("isReadPermission")) {
      continue;
    }
    const QUrl url(
        grant.callObjectMethod("getUri", "()Landroid/net/Uri;").toString());
    const TreeDocument at = treeDocumentOf(url);
    if (at.valid() && at.authority == QLatin1String(kTermuxAuthority)) {
      return treeDocumentUrl(at.authority, at.tree, at.tree);
    }
  }
  env.checkAndClearExceptions();
  return QUrl();
}

/** Whether Termux, and so its documents provider, is installed. */
bool hasTermux() {
  QJniEnvironment env;
  const QJniObject provider =
      context()
          .callObjectMethod("getPackageManager",
                            "()Landroid/content/pm/PackageManager;")
          .callObjectMethod(
              "resolveContentProvider",
              "(Ljava/lang/String;I)Landroid/content/pm/ProviderInfo;",
              QJniObject::fromString(QLatin1String(kTermuxAuthority))
                  .object<jstring>(),
              static_cast<jint>(0));
  return !env.checkAndClearExceptions() && provider.isValid();
}

/**
 * Android's folder picker, opened at Termux's home (TreePicker.kt keeps
 * the grant); the answer is looked for when the app is back on screen.
 */
void pickTermux() {
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
    QJniEnvironment env;
    const QJniObject activity = context();
    const QJniObject initial = QJniObject::callStaticObjectMethod(
        "android/provider/DocumentsContract", "buildDocumentUri",
        "(Ljava/lang/String;Ljava/lang/String;)Landroid/net/Uri;",
        QJniObject::fromString(QLatin1String(kTermuxAuthority))
            .object<jstring>(),
        QJniObject::fromString(QLatin1String(kTermuxHome)).object<jstring>());
    QJniObject intent("android/content/Intent");
    intent.callObjectMethod(
        "setClassName",
        "(Landroid/content/Context;Ljava/lang/String;)Landroid/content/Intent;",
        activity.object(),
        QJniObject::fromString(QStringLiteral(OWL_JAVA_CLASS("TreePicker")))
            .object<jstring>());
    intent.callObjectMethod(
        "putExtra",
        "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/Intent;",
        QJniObject::fromString(QStringLiteral("initial")).object<jstring>(),
        QJniObject::fromString(initial.toString()).object<jstring>());
    activity.callMethod<void>("startActivity", "(Landroid/content/Intent;)V",
                              intent.object());
    env.checkAndClearExceptions();
  });
}

#else

bool mediaAccess() { return true; }

#endif

}  // namespace

QString FileBrowser::storagePath() { return QDir::cleanPath(sharedStorage()); }

bool FileBrowser::isFolder(const QUrl& url) {
  if (url.isLocalFile()) return QFileInfo(url.toLocalFile()).isDir();
#ifdef Q_OS_ANDROID
  if (treeDocumentOf(url).valid()) {
    QJniEnvironment env;
    const QJniObject type = resolver().callObjectMethod(
        "getType", "(Landroid/net/Uri;)Ljava/lang/String;",
        uriOf(url).object());
    return !env.checkAndClearExceptions() && type.isValid() &&
           type.toString() == QLatin1String(kFolderType);
  }
#endif
  return false;
}

FileBrowser::FileBrowser(QObject* parent) : QAbstractListModel(parent) {
  settings_.beginGroup("browser");
  pool_.setMaxThreadCount(2);  // The folder on show, and one opened in it.

  storage_ = storagePath();
  places_ = placesNow();

  sort_ = SortKey(std::clamp(settings_.value("sort", ByName).toInt(),
                             static_cast<int>(ByName),
                             static_cast<int>(Scrambled)));
  ascending_ = settings_.value("ascending", true).toBool();
  scramble_seed_ = QRandomGenerator::global()->generate();
  show_hidden_ = settings_.value("showHidden", false).toBool();
  has_access_ = mediaAccess();

  // The listed files' tags came: the search by tags shows its files now.
  connect(&scope_, &owl::library::search::TagScope::tagsChanged, this, [this] {
    by_tags_ = !search_.isEmpty() && scope_.wants(query_);
    if (!search_.isEmpty()) rebuild();
  });
  connect(&scope_, &owl::library::search::TagScope::pathsChanged, this,
          &FileBrowser::scopePathsChanged);
  watcher_.setObjectName(QStringLiteral("browser"));
  changed_timer_.setSingleShot(true);
  changed_timer_.setInterval(kChangeDelayMs);
  connect(&watcher_, &QFileSystemWatcher::directoryChanged, this,
          [this](const QString& path) {
            changed_.insert(QUrl::fromLocalFile(path));
            changed_timer_.start();
          });
  connect(&changed_timer_, &QTimer::timeout, this, [this] {
    const QSet<QUrl> changed = std::exchange(changed_, {});
    for (const QUrl& folder : changed) {
      if (folder == folder_ || expanded_.contains(folder)) list(folder);
    }
  });
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    connect(thumbs, &owl::media::thumbs::ThumbService::factsChanged, this,
            &FileBrowser::factsChanged);
  }
  // Back from Settings, where the user may have granted the access, or from
  // the folder picker.
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationActive) return;
            checkAccess();
            checkTermux();
            readVolumes();
          });
  connect(&volumes::Watcher::instance(), &volumes::Watcher::changed, this,
          &FileBrowser::readVolumes);
  readVolumes();

  // The folder of the last run: a path before content trees came, a URL
  // since; a tree only while its grant lasts.
  const QString saved = settings_.value("folder").toString();
  QUrl folder = saved.startsWith(u'/') ? QUrl::fromLocalFile(saved)
                                       : QUrl(saved, QUrl::StrictMode);
  if (folder.isLocalFile()) {
    if (!QFileInfo(folder.toLocalFile()).isDir()) folder.clear();
  } else {
#ifdef Q_OS_ANDROID
    const TreeDocument at = treeDocumentOf(folder);
    const QUrl tree = termuxTree();
    if (!at.valid() || tree.isEmpty() || treeDocumentOf(tree).tree != at.tree) {
      folder.clear();
    }
#else
    folder.clear();
#endif
  }
  setFolder(folder.isEmpty() ? QUrl::fromLocalFile(storage_) : folder);
}

FileBrowser::~FileBrowser() {
  pool_.clear();
  pool_.waitForDone();  // A listing in progress posts back to this.
}

int FileBrowser::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant FileBrowser::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const Node& node = rows_.at(index.row());
  switch (role) {
    case kNameRole:
      return node.name;
    case kUrlRole:
      return node.url;
    case kKindRole:
      return static_cast<int>(node.folder
                                  ? owl::media::formats::ItemKind::Folder
                                  : owl::media::formats::itemKindOf(node.kind));
    case kIsFolderRole:
      return node.folder;
    case kDepthRole:
      return node.depth;
    case kExpandedRole:
      return node.expanded;
    case kCountRole:
      if (node.count < 0) return QString();
      return node.count == 1 ? tr("1 file") : tr("%1 files").arg(node.count);
    case kThumbnailRole:
      // image://thumb/…: made, kept and loaded by ThumbService, only for
      // the frames on screen.
      return node.folder ? QUrl()
                         : owl::media::thumbs::ThumbService::imageUrl(node.url);
    case kAspectRole:
      return node.folder ? 0.0 : factsOf(node.url).aspect;
    case kExtRole:
      return node.folder ? QString() : QFileInfo(node.name).suffix().toLower();
    case kDurationRole:
      return node.folder ? static_cast<qint64>(-1)
                         : factsOf(node.url).duration_ms;
    default:
      return {};
  }
}

QHash<int, QByteArray> FileBrowser::roleNames() const {
  return {{kNameRole, "name"},        {kUrlRole, "url"},
          {kKindRole, "kind"},        {kIsFolderRole, "isFolder"},
          {kDepthRole, "depth"},      {kExpandedRole, "expanded"},
          {kCountRole, "count"},      {kThumbnailRole, "thumbnail"},
          {kAspectRole, "aspect"},    {kExtRole, "ext"},
          {kDurationRole, "duration"}};
}

QString FileBrowser::folderName() const {
  if (folder_.isLocalFile()) {
    const QString path = folder_.toLocalFile();
    if (path == storage_) return tr("Storage");
    if (const volumes::Volume* volume = volumeOf(path);
        volume != nullptr && volume->path == path) {
      return volume->name;
    }
    if (path == QLatin1String(kTermuxHome)) return QStringLiteral("Termux");
    return QFileInfo(path).fileName();
  }
  const TreeDocument at = treeDocumentOf(folder_);
  if (at.isRoot() && at.authority == QLatin1String(kTermuxAuthority)) {
    return QStringLiteral("Termux");
  }
  const qsizetype cut =
      std::max(at.document.lastIndexOf(u'/'), at.document.lastIndexOf(u':'));
  return at.document.mid(cut + 1);
}

bool FileBrowser::canGoUp() const {
  if (!folder_.isLocalFile()) return !documents::parentOf(folder_).isEmpty();
  // Above the storage, Android lets apps read nothing (/storage/emulated).
  const QString path = folder_.toLocalFile();
  const volumes::Volume* volume = volumeOf(path);
  return path != storage_ && !QDir(path).isRoot() &&
         (volume == nullptr || volume->path != path);
}

int FileBrowser::place() const {
  int best = -1;
  qsizetype longest = -1;
  const TreeDocument at = treeDocumentOf(folder_);
  for (int index = 0; index < places_.size(); ++index) {
    const BrowserPlace& place = places_.at(index);
    if (at.valid()) {
      if (place.termux && at.authority == QLatin1String(kTermuxAuthority)) {
        return index;
      }
      continue;
    }
    // The innermost place holding the folder: Movies, not Storage.
    const QString path = place.url.toLocalFile();
    if (!path.isEmpty() && isUnder(folder_.toLocalFile(), path) &&
        path.size() > longest) {
      best = index;
      longest = path.size();
    }
  }
  return best;
}

QList<BrowserPlace> FileBrowser::placesNow() const {
  QList<BrowserPlace> places{{tr("Storage"), QUrl::fromLocalFile(storage_)}};
  for (const volumes::Volume& volume : volumes_) {
    places.append({volume.name, QUrl::fromLocalFile(volume.path)});
  }
  // In the design's order (README §8).
  for (const char* name : {"Movies", "Download", "Pictures", "Music", "DCIM"}) {
    const QString path = storage_ + QLatin1Char('/') + QLatin1String(name);
    if (QFileInfo(path).isDir()) {
      places.append({QLatin1String(name), QUrl::fromLocalFile(path)});
    }
  }
#ifdef Q_OS_ANDROID
  if (hasTermux()) {
    places.append({QStringLiteral("Termux"), QUrl(), true});
  }
#else
  // The Termux:X11 build runs in Termux: its home is a folder like any.
  if (QDir::homePath() == QLatin1String(kTermuxHome)) {
    places.append(
        {QStringLiteral("Termux"), QUrl::fromLocalFile(kTermuxHome), true});
  }
#endif
  return places;
}

const volumes::Volume* FileBrowser::volumeOf(const QString& path) const {
  const auto at =
      std::ranges::find_if(volumes_, [&path](const volumes::Volume& volume) {
        return isUnder(path, volume.path);
      });
  return at != volumes_.cend() ? &*at : nullptr;
}

bool FileBrowser::updateAccess() {
  const volumes::Volume* volume =
      folder_.isLocalFile() ? volumeOf(folder_.toLocalFile()) : nullptr;
  // A drive answers for itself: the permission alone may not open it yet.
  const bool access = volume != nullptr ? QFileInfo(volume->path).isReadable()
                                        : !folder_.isLocalFile() || has_access_;
  const bool closed = !access && volume != nullptr && allFilesAccess();
  const bool refused = closed && volumes::processOpensDrives();
  const bool restart = closed && !refused;
  const bool changed = access != folder_access_ || restart != needs_restart_ ||
                       refused != drive_refused_;
  folder_access_ = access;
  needs_restart_ = restart;
  drive_refused_ = refused;
  if (changed && closed) {
    owl::core::applog::warning(owl::core::applog::kStorage,
                               "volumes: {} is closed: {}",
                               volume->path.toStdString(),
                               refused ? "refused with every access given"
                                       : "the app must start again");
  }
  return changed;
}

void FileBrowser::readVolumes() {
#ifdef Q_OS_ANDROID
  owl::external::qt::async::start(pool_, "volumes read", [this] {
    QMetaObject::invokeMethod(
        this, [this, now = volumes::mounted()] { setVolumes(now); },
        Qt::QueuedConnection);
  });
#endif
}

void FileBrowser::setVolumes(const QList<volumes::Volume>& volumes) {
  if (volumes == volumes_) {
    // The same, though the one on show may read now.
    checkAccess();
    return;
  }
  const bool on_volume =
      folder_.isLocalFile() && volumeOf(folder_.toLocalFile()) != nullptr;
  volumes_ = volumes;
  places_ = placesNow();
  emit placesChanged();
  emit placeChanged();
  if (on_volume && volumeOf(folder_.toLocalFile()) == nullptr) {
    setFolder(QUrl::fromLocalFile(storage_));  // Its drive went.
    return;
  }
  // The last run's folder, known only now to be a drive's: its name and
  // whether there is anything above it are others.
  if (!on_volume && folder_.isLocalFile() &&
      volumeOf(folder_.toLocalFile()) != nullptr) {
    emit folderChanged();
  }
  checkAccess();
}

void FileBrowser::setSearch(const QString& search) {
  const QString text = search.trimmed();
  if (text == search_) return;
  search_ = text;
  query_ = owl::library::search::SearchQuery::parse(search_);
  by_tags_ = !search_.isEmpty() && scope_.wants(query_);
  emit searchChanged();
  updateScope();
  rebuild();
}

void FileBrowser::updateScope() {
  if (search_.isEmpty()) return;
  // Every local file listed, the folders opened inside included.
  QStringList paths;
  for (const QList<Node>& nodes : std::as_const(listings_)) {
    for (const Node& node : nodes) {
      if (!node.folder && node.url.isLocalFile()) {
        paths.append(node.url.toLocalFile());
      }
    }
  }
  paths.sort();  // The same files, the same scope: not read again.
  scope_.setPaths(paths);
}

void FileBrowser::setShowHidden(bool show) {
  if (show == show_hidden_) return;
  show_hidden_ = show;
  settings_.setValue("showHidden", show_hidden_);
  emit showHiddenChanged();
  rebuild();
}

void FileBrowser::openFolderUrl(const QUrl& folder) {
  if (folder.isLocalFile() ? !QFileInfo(folder.toLocalFile()).isDir()
                           : !treeDocumentOf(folder).valid()) {
    return;
  }
  setFolder(folder.isLocalFile()
                ? QUrl::fromLocalFile(QDir::cleanPath(folder.toLocalFile()))
                : folder);
}

void FileBrowser::openPlace(int index) {
  if (index < 0 || index >= places_.size()) return;
  const BrowserPlace& place = places_.at(index);
#ifdef Q_OS_ANDROID
  if (place.termux) {
    const QUrl tree = termuxTree();
    if (!tree.isEmpty()) {
      openFolderUrl(tree);
    } else {
      termux_asked_ = true;
      pickTermux();
    }
    return;
  }
#endif
  if (volumeOf(place.url.toLocalFile()) != nullptr) {
    // Not openFolderUrl(): without the access a drive isn't even a folder,
    // and its place is where the access is asked for.
    setFolder(place.url);
    return;
  }
  openFolderUrl(place.url);
}

void FileBrowser::goUp() {
  if (!canGoUp()) return;
  if (folder_.isLocalFile()) {
    openFolderUrl(
        QUrl::fromLocalFile(QFileInfo(folder_.toLocalFile()).absolutePath()));
  } else {
    openFolderUrl(documents::parentOf(folder_));
  }
}

void FileBrowser::toggle(int row) {
  if (row < 0 || row >= rows_.size() || !rows_.at(row).folder) return;
  const QUrl folder = rows_.at(row).url;
  if (expanded_.remove(folder)) {
    rebuild();
  } else {
    expanded_.insert(folder);
    rebuild();  // Its icon opens now; its files come with the listing.
    if (!listings_.contains(folder)) list(folder);
  }
  watch();
}

void FileBrowser::refresh() {
  if (!hasAccess()) return;
  list(folder_);
  for (const QUrl& folder : std::as_const(expanded_)) {
    if (listings_.contains(folder)) list(folder);
  }
}

void FileBrowser::keepTop(int row) {
  if (row < 0 || row >= rows_.size()) return;
  tops_.keep(folder_, rows_.at(row).url);
}

int FileBrowser::keptTop() const {
  const QUrl top = tops_.top(folder_);
  if (top.isEmpty()) return -1;
  for (int row = 0; row < rows_.size(); ++row) {
    if (rows_.at(row).url == top) return row;
  }
  return -1;
}

QList<QUrl> FileBrowser::shownFiles() const {
  QList<QUrl> files;
  for (const Node& node : rows_) {
    if (!node.folder) files.append(node.url);
  }
  return files;
}

void FileBrowser::requestAccess() {
#ifdef Q_OS_ANDROID
  const bool on_volume =
      folder_.isLocalFile() && volumeOf(folder_.toLocalFile()) != nullptr;
  if (!on_volume && !mediaAccess()) {
    // The gallery's permissions: Android's own question, in the app.
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
      QJniObject::callStaticMethod<jboolean>(
          OWL_JNI_CLASS("AppAccess"), "askMediaAccess",
          "(Landroid/app/Activity;)Z", context().object());
      QJniEnvironment().checkAndClearExceptions();
    });
    return;
  }
#endif
  openAllFilesAccess();
}

void FileBrowser::restartApp() { owl::android::app::restartApp(); }

bool FileBrowser::hasAllFilesAccess() { return allFilesAccess(); }

void FileBrowser::openAllFilesAccess() {
#ifdef Q_OS_ANDROID
  QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
    QJniEnvironment env;
    const QJniObject activity = context();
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

void FileBrowser::sortBy(SortKey key, bool ascending) {
  sort_ = key;
  ascending_ = ascending;
  // Each "Scramble" deals a new order.
  if (key == Scrambled) scramble_seed_ = QRandomGenerator::global()->generate();
  settings_.setValue("sort", static_cast<int>(key));
  settings_.setValue("ascending", ascending);
  rebuild();
}

void FileBrowser::pathMoved(const QUrl& from, const QUrl& to) {
  if (!from.isLocalFile() || !folder_.isLocalFile()) return;
  const QString old_path = from.toLocalFile();
  const QString folder = folder_.toLocalFile();
  if (isUnder(folder, old_path)) {
    openFolderUrl(
        QUrl::fromLocalFile(to.toLocalFile() + folder.mid(old_path.size())));
    return;
  }
  // The watcher sees it too, a moment later.
  refresh();
}

void FileBrowser::pathRemoved(const QUrl& url) {
  Q_UNUSED(url)  // Whatever went, the nearest folder left is shown.
  if (!folder_.isLocalFile()) {
    refresh();
    return;
  }
  QString folder = folder_.toLocalFile();
  while (!QFileInfo(folder).isDir() && folder != storage_ &&
         folder.startsWith(storage_)) {
    folder = QFileInfo(folder).absolutePath();
  }
  if (folder != folder_.toLocalFile()) {
    openFolderUrl(
        QUrl::fromLocalFile(QFileInfo(folder).isDir() ? folder : storage_));
  } else {
    refresh();
  }
}

void FileBrowser::list(const QUrl& folder) {
  if (listing_.contains(folder)) return;
  listing_.insert(folder);
  if (folder == folder_) setBusy(true);
  const quint64 generation = generation_;
  owl::external::qt::async::start(
      pool_, "folder read", [this, folder, generation] {
        QList<Node> nodes;
        bool ok = true;
        if (folder.isLocalFile()) {
          nodes = listLocal(folder.toLocalFile());
        } else {
#ifdef Q_OS_ANDROID
          const std::optional<QList<Node>> listed = listContent(folder);
          ok = listed.has_value();
          if (ok) nodes = *listed;
#else
      ok = false;
#endif
        }
        QMetaObject::invokeMethod(
            this,
            [this, folder, ok, nodes, generation] {
              listed(folder, ok, nodes, generation);
            },
            Qt::QueuedConnection);
      });
}

void FileBrowser::listed(const QUrl& folder, bool ok, const QList<Node>& nodes,
                         quint64 generation) {
  if (generation != generation_) return;  // Another folder is on show now.
  listing_.remove(folder);
  if (folder == folder_) setBusy(false);
  if (!ok && folder == folder_) {
    // The tree's grant is gone (or Termux): back to the storage.
    setFolder(QUrl::fromLocalFile(storage_));
    return;
  }
  // Their shapes and lengths, learnt in the background (ThumbService).
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    QList<QUrl> files;
    for (const Node& node : nodes) {
      if (!node.folder) files.append(node.url);
    }
    thumbs->want(files);
  }
  listings_.insert(folder, nodes);
  updateScope();
  rebuild();
  watch();
}

bool FileBrowser::shows(const Node& node) const {
  if (!show_hidden_ && node.name.startsWith(u'.')) return false;
  if (node.folder || search_.isEmpty()) return true;
  if (!by_tags_) return node.name.contains(search_, Qt::CaseInsensitive);
  // A filter narrows: every term met (the `~` ones as one), none excluded.
  return scope_.matches(
      node.url.isLocalFile() ? node.url.toLocalFile() : QString(), node.name,
      query_, query_.termCount());
}

bool FileBrowser::before(const Node& a, const Node& b) const {
  if (a.folder != b.folder) return a.folder;  // Folders first.
  int order = 0;
  if (!a.folder) {
    const auto numbers = [](qint64 x, qint64 y) {
      return x == y ? 0 : x < y ? -1 : 1;
    };
    switch (sort_) {
      case ByDate:
        order = numbers(a.modified, b.modified);
        break;
      case BySize:
        order = numbers(a.size, b.size);
        break;
      case ByType:
        order = qcore::naturalCompare(QFileInfo(a.name).suffix(),
                                      QFileInfo(b.name).suffix());
        break;
      case Scrambled:
        return qHash(a.name, scramble_seed_) < qHash(b.name, scramble_seed_);
      case ByName:
        break;
    }
  }
  if (order == 0) order = qcore::naturalCompare(a.name, b.name);
  // Scrambled files apart, folders follow the name's direction.
  const bool ascending = sort_ == Scrambled || ascending_;
  return ascending ? order < 0 : order > 0;
}

void FileBrowser::flatten(const QUrl& folder, int depth,
                          QList<Node>& rows) const {
  const auto listing = listings_.constFind(folder);
  if (listing == listings_.cend()) return;
  QList<Node> nodes;
  for (const Node& node : *listing) {
    if (shows(node)) nodes.append(node);
  }
  std::sort(nodes.begin(), nodes.end(),
            [this](const Node& a, const Node& b) { return before(a, b); });
  for (Node& node : nodes) {
    node.depth = depth;
    node.expanded = node.folder && expanded_.contains(node.url);
    rows.append(node);
    if (node.expanded) flatten(node.url, depth + 1, rows);
  }
}

void FileBrowser::rebuild() {
  QList<Node> next;
  flatten(folder_, 0, next);
  // The rows alike at both ends stay; the ones between are replaced, so the
  // view keeps its place and its frames.
  const auto same = [](const Node& a, const Node& b) {
    return a.url == b.url && a.depth == b.depth;
  };
  const qsizetype old_count = rows_.size();
  const qsizetype new_count = next.size();
  qsizetype head = 0;
  while (head < old_count && head < new_count &&
         same(rows_.at(head), next.at(head))) {
    ++head;
  }
  qsizetype tail = 0;
  while (tail < old_count - head && tail < new_count - head &&
         same(rows_.at(old_count - 1 - tail), next.at(new_count - 1 - tail))) {
    ++tail;
  }
  if (old_count - tail > head) {
    beginRemoveRows(QModelIndex(), static_cast<int>(head),
                    static_cast<int>(old_count - tail - 1));
    rows_.remove(head, old_count - tail - head);
    endRemoveRows();
  }
  if (new_count - tail > head) {
    beginInsertRows(QModelIndex(), static_cast<int>(head),
                    static_cast<int>(new_count - tail - 1));
    for (qsizetype row = head; row < new_count - tail; ++row) {
      rows_.insert(row, next.at(row));
    }
    endInsertRows();
  }
  // The rows kept may have opened, closed or been counted again.
  for (qsizetype row = 0; row < rows_.size(); ++row) {
    Node& node = rows_[row];
    const Node& fresh = next.at(row);
    if (node.expanded == fresh.expanded && node.count == fresh.count &&
        node.size == fresh.size && node.modified == fresh.modified) {
      continue;
    }
    node = fresh;
    emit dataChanged(index(static_cast<int>(row)), index(static_cast<int>(row)),
                     {kExpandedRole, kCountRole});
  }
}

void FileBrowser::setFolder(const QUrl& folder) {
  ++generation_;
  folder_ = folder;
  settings_.setValue("folder", folder_.toString(QUrl::FullyEncoded));
  listings_.clear();
  listing_.clear();
  expanded_.clear();
  beginResetModel();
  rows_.clear();
  endResetModel();
  setBusy(false);
  updateAccess();
  emit folderChanged();
  emit placeChanged();
  emit hasAccessChanged();
  if (hasAccess()) list(folder_);
  watch();
}

void FileBrowser::setBusy(bool busy) {
  if (busy == busy_) return;
  busy_ = busy;
  emit busyChanged();
}

void FileBrowser::watch() {
  QStringList wanted;
  const auto add = [&wanted](const QUrl& folder) {
    if (folder.isLocalFile()) wanted.append(folder.toLocalFile());
  };
  add(folder_);
  for (const QUrl& folder : std::as_const(expanded_)) {
    if (listings_.contains(folder)) add(folder);
  }
  const QStringList watched = watcher_.directories();
  for (const QString& path : watched) {
    if (!wanted.contains(path)) watcher_.removePath(path);
  }
  for (const QString& path : std::as_const(wanted)) {
    if (!watched.contains(path) && QFileInfo(path).isDir()) {
      watcher_.addPath(path);
    }
  }
}

void FileBrowser::checkAccess() {
  has_access_ = mediaAccess();
  if (!updateAccess()) return;
  emit hasAccessChanged();
  if (hasAccess()) refresh();
}

void FileBrowser::checkTermux() {
#ifdef Q_OS_ANDROID
  if (!std::exchange(termux_asked_, false)) return;
  const QUrl tree = termuxTree();
  if (!tree.isEmpty()) openFolderUrl(tree);
#endif
}

owl::media::thumbs::ThumbService::Facts FileBrowser::factsOf(const QUrl& url) {
  owl::media::thumbs::ThumbService* thumbs =
      owl::media::thumbs::ThumbService::instance();
  return thumbs ? thumbs->facts(url)
                : owl::media::thumbs::ThumbService::Facts();
}

void FileBrowser::factsChanged(const QList<QUrl>& sources) {
  const QSet<QUrl> changed(sources.cbegin(), sources.cend());
  for (qsizetype row = 0; row < rows_.size(); ++row) {
    if (!changed.contains(rows_.at(row).url)) continue;
    emit dataChanged(index(static_cast<int>(row)), index(static_cast<int>(row)),
                     {kAspectRole, kDurationRole});
  }
}

}  // namespace owl::storage

#include "moc_filebrowser.cpp"  // IWYU pragma: keep

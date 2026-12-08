// SPDX-License-Identifier: BSD-3-Clause

#include "mediaindex.h"

#include <QDir>
#include <QDirListing>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMutexLocker>
#include <QSet>
#include <QTimeZone>
#include <algorithm>
#include <utility>

#include "mediadb.h"
#include "threadpriority.h"

namespace owl::library::database {

namespace {

/** The folders looked into below a root (see the class comment). */
constexpr int kMaxDepth = 3;
/** The files whose tags one transaction keeps (the import's batch). */
constexpr qsizetype kTagBatch = 50;

}  // namespace

std::atomic<MediaIndex*> MediaIndex::instance_{nullptr};

MediaIndex::MediaIndex(QStringList roots, TagReader read_tags, QObject* parent)
    : QObject(parent), roots_(std::move(roots)), read_tags_(read_tags) {
  instance_ = this;
  // The import of the tags waits while the app is off the screen (it may
  // read thousands of files: no heat nor battery spent behind another app).
  // Not the state now: with no window shown yet it is inactive.
  if (const auto* gui = qobject_cast<QGuiApplication*>(qApp)) {
    connect(gui, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
              setForeground(state == Qt::ApplicationActive);
            });
  }
  thread_ = QThread::create([this] {
    // Nice 10: QThread::LowPriority is ignored on Linux, and Idle would be
    // SCHED_IDLE, which a busy software decode could starve for good.
    owl::core::lowerThisThread();
    run();
  });
  thread_->setObjectName(QStringLiteral("MediaIndex"));
  thread_->start();
}

MediaIndex::~MediaIndex() {
  {
    const QMutexLocker lock(&mutex_);
    quit_ = true;
  }
  // Or closing the app would wait for a walk of the whole storage to end.
  stop_ = true;
  wake_.wakeOne();
  thread_->wait();
  delete thread_;
  MediaIndex* self = this;
  instance_.compare_exchange_strong(self, nullptr);
}

MediaIndex* MediaIndex::instance() { return instance_; }

QStringList MediaIndex::rootsIn(const QString& storage) {
  const QDir dir(storage);
  return {dir.filePath(QStringLiteral("Movies")),
          dir.filePath(QStringLiteral("Download")),
          dir.filePath(QStringLiteral("DCIM")),
          dir.filePath(QStringLiteral("Pictures")),
          dir.filePath(QStringLiteral("Music"))};
}

void MediaIndex::rescan() {
  const QMutexLocker lock(&mutex_);
  pending_ = true;
  scanning_ = true;
  wake_.wakeOne();
}

QList<IndexedMedia> MediaIndex::media() const {
  const QMutexLocker lock(&mutex_);
  return media_;
}

bool MediaIndex::scanning() const {
  const QMutexLocker lock(&mutex_);
  return scanning_;
}

void MediaIndex::setForeground(bool foreground) {
  // Before the lock: an import that stops off the screen reads it after
  // keeping import_left_, so one of the two sees the other.
  foreground_ = foreground;
  if (!foreground) return;
  const QMutexLocker lock(&mutex_);
  if (!import_left_) return;
  import_asked_ = true;
  wake_.wakeOne();
}

void MediaIndex::run() {
  for (;;) {
    bool walk_now = false;
    {
      QMutexLocker lock(&mutex_);
      while (!quit_ && !pending_ && !import_asked_) wake_.wait(&mutex_);
      if (quit_) return;
      walk_now = pending_;
      pending_ = false;  // One asked from now on runs after this one.
      import_asked_ = false;
      walking_ = walk_now;
    }
    if (walk_now && !walkOnce()) return;
    // The tags inside the files, after the walk said what it found: the
    // home screen doesn't wait for them.
    if (!read_tags_ || !MediaDb::instance()) continue;
    const bool left = importTags(media());
    if (stop_) return;
    {
      const QMutexLocker lock(&mutex_);
      import_left_ = left;
      // Back on the screen while it was stopping: on with it.
      if (left && foreground_) import_asked_ = true;
    }
    QMetaObject::invokeMethod(
        this, [this] { emit tagsRead(); }, Qt::QueuedConnection);
  }
}

bool MediaIndex::walkOnce() {
  QList<IndexedMedia> found = walk();
  if (stop_) return false;  // Unfinished: nobody reads it any more.
  // What the files said, for the drawer's sort (MediaDb), from this
  // thread.
  if (MediaDb* db = MediaDb::instance()) {
    QList<MediaDb::KeptFile> kept;
    kept.reserve(found.size());
    for (const IndexedMedia& medium : std::as_const(found)) {
      owl::library::FileFacts facts;
      facts.size = medium.size;
      facts.modified = medium.modified.toMSecsSinceEpoch();
      facts.folder = medium.folder;
      kept.append({medium.source.toLocalFile(), facts, medium.name,
                   MediaDb::kindOf(medium.name)});
    }
    db->putFiles(kept);
  }
  {
    const QMutexLocker lock(&mutex_);
    media_ = std::move(found);
    walking_ = false;
  }
  QMetaObject::invokeMethod(this, [this] { walked(); }, Qt::QueuedConnection);
  return true;
}

bool MediaIndex::importTags(const QList<IndexedMedia>& media) const {
  MediaDb* db = MediaDb::instance();
  QList<MediaDb::FileTags> batch;
  batch.reserve(kTagBatch);
  for (const IndexedMedia& medium : media) {
    if (stop_) break;  // The app is closing: keep what was read.
    const QString path = medium.source.toLocalFile();
    const qint64 modified = medium.modified.toMSecsSinceEpoch();
    if (db->tagsReadAt(path) == modified) continue;  // Read, not changed.
    // Between two batches: off the screen, the rest waits.
    if (batch.isEmpty() && !foreground_) return true;
    batch.append(
        {path, modified,
         read_tags_(path).value_or(QList<owl::library::post::PostTag>())});
    if (batch.size() == kTagBatch) {
      db->putFileTags(batch);
      batch.clear();
    }
  }
  if (!batch.isEmpty()) db->putFileTags(batch);
  return false;
}

QList<IndexedMedia> MediaIndex::walk() const {
  struct Folder {
    QString path;
    int depth = 0;
  };
  QList<Folder> folders;
  for (const QString& root : roots_) {
    folders.append({QDir::cleanPath(QFileInfo(root).absoluteFilePath()), 0});
  }
  QList<IndexedMedia> found;
  QSet<QString> seen;  // A root given twice, or inside another.
  while (!folders.isEmpty()) {
    const Folder folder = folders.takeLast();
    // QDirListing leaves hidden entries out already; the name check below
    // keeps that true wherever a listing doesn't.
    for (const QDirListing::DirEntry& entry :
         QDirListing(folder.path, QDirListing::IteratorFlag::ExcludeOther)) {
      if (stop_) return found;
      const QString name = entry.fileName();
      if (name.startsWith(QLatin1Char('.'))) continue;
      if (entry.isDir()) {
        // Not through a link: Termux's home and this rootfs point at each
        // other.
        if (entry.isSymLink() || folder.depth >= kMaxDepth ||
            (folder.depth == 0 && name == QLatin1String("Android"))) {
          continue;
        }
        folders.append({entry.filePath(), folder.depth + 1});
        continue;
      }
      if (!entry.isFile()) continue;
      const owl::media::formats::MediaKind kind =
          owl::media::formats::mediaKindOf(name);
      if (kind == owl::media::formats::MediaKind::kNone) continue;
      const QString path = entry.filePath();
      if (seen.contains(path)) continue;
      seen.insert(path);
      found.append({QUrl::fromLocalFile(path), name, folder.path,
                    entry.lastModified(QTimeZone::LocalTime), entry.size(),
                    kind});
    }
  }
  std::sort(found.begin(), found.end(),
            [](const IndexedMedia& a, const IndexedMedia& b) {
              if (a.modified != b.modified) return a.modified > b.modified;
              if (a.name != b.name) return a.name < b.name;
              return a.folder < b.folder;
            });
  return found;
}

void MediaIndex::walked() {
  {
    const QMutexLocker lock(&mutex_);
    // Still scanning while a walk asked meanwhile waits or runs.
    if (!pending_ && !walking_) scanning_ = false;
  }
  emit changed();
}

}  // namespace owl::library::database

#include "moc_mediaindex.cpp"  // IWYU pragma: keep

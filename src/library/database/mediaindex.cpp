// SPDX-License-Identifier: BSD-3-Clause

#include "mediaindex.h"

#include <owl/async/registry.h>

#include <QDir>
#include <QDirListing>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMutexLocker>
#include <QSet>
#include <QTimeZone>
#include <algorithm>
#include <chrono>
#include <utility>

#include "mediadb.h"
#include "threadpriority.h"

namespace owl::library::database {

namespace {

/** The folders looked into below a root (see the class comment). */
constexpr int kMaxDepth = 3;

/** Whether the app is on the screen in state: hidden or suspended isn't. */
bool onScreenIn(Qt::ApplicationState state) {
  return state != Qt::ApplicationHidden && state != Qt::ApplicationSuspended;
}

}  // namespace

std::atomic<MediaIndex*> MediaIndex::instance_{nullptr};

MediaIndex::MediaIndex(QStringList roots, QObject* parent)
    : QObject(parent), roots_(std::move(roots)) {
  instance_ = this;
  // The reading of the tags inside the files stops while the app is off
  // the screen (the user's phone heats; the next walk goes on from there).
  if (const auto* gui =
          qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
    on_screen_ = onScreenIn(QGuiApplication::applicationState());
    connect(
        gui, &QGuiApplication::applicationStateChanged, this,
        [this](Qt::ApplicationState state) { on_screen_ = onScreenIn(state); });
  }
  thread_ = owl::async::thread<QThread>::create("MediaIndex", [this] {
    // Nice 10: QThread::LowPriority is ignored on Linux, and Idle would be
    // SCHED_IDLE, which a busy software decode could starve for good.
    owl::core::lowerThisThread();
    run();
  });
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
  thread_.reset();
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

void MediaIndex::setTagReader(TagReader reader) { tag_reader_ = reader; }

void MediaIndex::setOnScreen(bool on) { on_screen_ = on; }

void MediaIndex::run() {
  for (;;) {
    {
      QMutexLocker lock(&mutex_);
      while (!quit_ && !pending_) wake_.wait(&mutex_);
      if (quit_) return;
      pending_ = false;  // One asked from now on runs after this one.
      walking_ = true;
    }
    // Minutes in all; the limit is one step's (a folder, a file, a batch):
    // each beats.
    const owl::async::Busy busy("walk the storage", std::chrono::minutes(1));
    QList<IndexedMedia> found = walk();
    if (stop_) return;  // Unfinished: nobody reads it any more.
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
      owl::async::heartbeat();
      db->putFiles(kept);
    }
    {
      const QMutexLocker lock(&mutex_);
      media_ = found;  // Shared, not copied: importTags() reads it too.
      walking_ = false;
    }
    QMetaObject::invokeMethod(this, [this] { walked(); }, Qt::QueuedConnection);
    // After the Home has what the walk found: the tags take long the first
    // time (every file), and nothing waits for them.
    importTags(found);
  }
}

void MediaIndex::importTags(const QList<IndexedMedia>& found) {
  const TagReader reader = tag_reader_;
  MediaDb* const db = MediaDb::instance();
  if (!reader || !db) return;
  int read = 0;
  QList<MediaDb::FileTags> batch;
  batch.reserve(kTagBatch);
  const auto keep = [this, db, &batch, &read] {
    if (batch.isEmpty()) return;
    db->putFileTags(batch);
    read += static_cast<int>(batch.size());
    emit tagsImported(static_cast<int>(batch.size()));
    batch.clear();
  };
  for (const IndexedMedia& medium : found) {
    // Between batches only: one stopped in the middle would be read again.
    if (batch.isEmpty() && (stop_ || !on_screen_)) break;
    const QString path = medium.source.toLocalFile();
    const qint64 modified = medium.modified.toMSecsSinceEpoch();
    // Read already, and unchanged since (files.tags_read).
    owl::async::heartbeat();
    if (db->tagsReadAt(path) == modified) continue;
    batch.append({path, modified, reader(path)});
    if (batch.size() >= kTagBatch) keep();
  }
  keep();
  emit tagsPassEnded(read);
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
    owl::async::heartbeat();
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

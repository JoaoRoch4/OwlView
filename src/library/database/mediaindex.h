// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIAINDEX_H
#define MEDIAINDEX_H

#include <QDateTime>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QUrl>
#include <QWaitCondition>
#include <atomic>
#include <optional>

#include "mediakind.h"
#include "posttags.h"

namespace owl::library::database {

/** A video, audio file or picture found on the phone. */
struct IndexedMedia {
  QUrl source;
  QString name;   /**< The file's name, extension included. */
  QString folder; /**< The absolute path of the folder that holds it. */
  QDateTime modified;
  qint64 size = 0; /**< Bytes. */
  owl::media::formats::MediaKind kind = owl::media::formats::MediaKind::kNone;
};

/**
 * The media in the phone's media folders, for the home screen (HomeFeed):
 * the files mediaKindOf() takes, newest first. The folders are walked on a
 * thread of its own, never the interface's, so the home screen opens at once
 * whatever they hold, and with nothing in them (no "All files access") it
 * only finds them empty.
 *
 * From each root it looks at most 3 folders down: a file counts the folders
 * between the root and it, so root/a.mp4 is at depth 0, root/1/2/3/a.mp4 at
 * depth 3 (found) and root/1/2/3/4/a.mp4 at depth 4 (left out). Hidden
 * folders and files (a leading dot), folder links (Termux's home and this
 * rootfs point at each other) and a folder named Android directly under a
 * root (apps' data) are left out.
 *
 * After each walk, on the same thread, it imports the tags kept inside the
 * files (the Image Board Helper's downloads, those from before the search
 * too, and any that came by the browser) into the MediaDb: only the files
 * whose date modified differs from MediaDb::tagsReadAt() (all of them the
 * first time), in batches of 50, each in one transaction. Between two
 * batches it stops when the app leaves the screen, and goes on when it is
 * back.
 */
class MediaIndex : public QObject {
  Q_OBJECT

 public:
  /**
   * The tags kept inside the file at path; none when it keeps none or can't
   * be read. Called on the index's thread. The app's is embeddedTags().
   */
  using TagReader = std::optional<QList<owl::library::post::PostTag>> (*)(
      const QString& path);

  /**
   * roots: the folders to walk; one that doesn't exist is found empty.
   * read_tags: what reads the tags inside the files; without it nothing is
   * imported.
   */
  explicit MediaIndex(QStringList roots, TagReader read_tags = nullptr,
                      QObject* parent = nullptr);
  ~MediaIndex() override;

  /** The one made last (main()'s, for HomeFeed); null when none is alive. */
  static MediaIndex* instance();

  /**
   * The media folders of storage (FileBrowser::storagePath()): its Movies,
   * Download, DCIM, Pictures and Music.
   */
  static QStringList rootsIn(const QString& storage);

  /**
   * Walks the roots again, on the index's thread; returns at once. One walk
   * at a time: one asked meanwhile runs after it.
   */
  void rescan();
  /** What the last walk found, newest first (by name when as new). */
  QList<IndexedMedia> media() const;
  /** From rescan() until the walks asked are over and changed() said so. */
  bool scanning() const;
  /**
   * Whether the app is on the screen, which the import of the tags needs.
   * Followed from QGuiApplication::applicationState() (only
   * Qt::ApplicationActive is on the screen); any thread. Back on the screen,
   * an import that stopped goes on.
   */
  void setForeground(bool foreground);

 signals:
  /**
   * A walk is over (media() holds what it found, even nothing); on the
   * index's own thread, not the walking one.
   */
  void changed();
  /**
   * An import of the tags inside the files is over, every file read or
   * stopped off the screen; on the index's own thread. Never without a
   * TagReader or a MediaDb.
   */
  void tagsRead();

 private:
  void run(); /**< The walking thread. */
  /**
   * One walk, kept in media_ and the MediaDb, and walked() asked for; false
   * when stop_ cut it short.
   */
  bool walkOnce();
  /**
   * Every medium under the roots; stops early (the list unfinished) once
   * stop_ is set.
   */
  QList<IndexedMedia> walk() const;
  /** On the index's thread, after a walk. */
  void walked();
  /**
   * Reads the tags inside media's files into the MediaDb, on the walking
   * thread; true if it stopped off the screen with files left.
   */
  bool importTags(const QList<IndexedMedia>& media) const;

  const QStringList roots_;
  const TagReader read_tags_;
  std::atomic<bool> stop_ = false; /**< Read at each entry while walking. */
  /** setForeground(); read before each batch of the import. */
  std::atomic<bool> foreground_ = true;

  QThread* thread_ = nullptr;
  mutable QMutex mutex_; /**< Guards what follows, shared with the thread. */
  QWaitCondition wake_;
  QList<IndexedMedia> media_;
  bool pending_ = false;  /**< A walk asked, not started yet. */
  bool walking_ = false;  /**< The thread is walking. */
  bool scanning_ = false; /**< scanning(). */
  bool quit_ = false;
  bool import_left_ = false;  /**< An import stopped with files left. */
  bool import_asked_ = false; /**< Go on with it, without a walk. */

  static std::atomic<MediaIndex*> instance_;
};

}  // namespace owl::library::database

#endif  // MEDIAINDEX_H

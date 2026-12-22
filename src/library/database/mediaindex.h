// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIAINDEX_H
#define MEDIAINDEX_H

#include <owl/external/qt/async/thread.h>

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QUrl>
#include <QWaitCondition>
#include <atomic>
#include <memory>

#include "mediakind.h"
#include "posttags.h"
#include "threadsafety.h"

namespace owl::library::database {

/** A video, audio file or picture found on the phone. */
struct IndexedMedia {
  QUrl source;
  QString name;   /**< The file's name, extension included. */
  QString folder; /**< The absolute path of the folder that holds it. */
  QDateTime modified;
  qint64 size = 0; /**< Bytes. */
  owl::media::formats::MediaKind kind = owl::media::formats::MediaKind::kNone;

  /** A walk that found the same files changes nothing (HomeFeed). */
  friend bool operator==(const IndexedMedia&, const IndexedMedia&) = default;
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
 */
class MediaIndex : public QObject {
  Q_OBJECT

 public:
  /** roots: the folders to walk; one that doesn't exist is found empty. */
  explicit MediaIndex(QStringList roots, QObject* parent = nullptr);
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

  /** What reads the tags inside a file: readFileTags() in the app. */
  using TagReader = QList<owl::library::post::PostTag> (*)(const QString&);
  /**
   * Reads the tags inside the files into MediaDb after each walk, with
   * reader (main() hands readFileTags() over; none, nothing is read). The
   * first walk reads every file, the later ones only those whose date
   * modified changed (MediaDb::tagsReadAt()), in batches of kTagBatch, each
   * batch one transaction.
   */
  void setTagReader(TagReader reader);
  /**
   * Whether the app is on the screen: off it, the reading of the tags stops
   * between batches and the next walk goes on from there. The app's state
   * sets it (hidden or suspended is off); a test may too.
   */
  void setOnScreen(bool on);

  /** The files read in one batch of the tags inside them. */
  static constexpr int kTagBatch = 50;

 signals:
  /**
   * A walk is over (media() holds what it found, even nothing); on the
   * index's own thread, not the walking one.
   */
  void changed();
  /**
   * A batch of the tags inside the files is in MediaDb: files read in it.
   * On the walking thread (a test stops the reading from there).
   */
  void tagsImported(int files);
  /**
   * A walk's reading of the tags inside the files ended, done or stopped:
   * files read in all. Only with a tag reader and a MediaDb.
   */
  void tagsPassEnded(int files);

 private:
  void run(); /**< The walking thread. */
  /**
   * Every medium under the roots; stops early (the list unfinished) once
   * stop_ is set.
   */
  QList<IndexedMedia> walk() const;
  /** On the index's thread, after a walk. */
  void walked();
  /**
   * The walking thread, after a walk: the tags inside found's files whose
   * date modified isn't the one they were read at, into MediaDb.
   */
  void importTags(const QList<IndexedMedia>& found);

  const QStringList roots_;
  std::atomic<bool> stop_ = false; /**< Read at each entry while walking. */
  std::atomic<TagReader> tag_reader_ = nullptr;
  std::atomic<bool> on_screen_ = true; /**< setOnScreen(), read by batch. */

  std::unique_ptr<owl::async::thread<QThread>> thread_;
  mutable owl::core::Mutex mutex_{
      "the media index"}; /**< Guards what follows, shared with the thread. */
  QWaitCondition wake_;
  QList<IndexedMedia> media_;
  bool pending_ = false;  /**< A walk asked, not started yet. */
  bool walking_ = false;  /**< The thread is walking. */
  bool scanning_ = false; /**< scanning(). */
  bool quit_ = false;

  static std::atomic<MediaIndex*> instance_;
};

}  // namespace owl::library::database

#endif  // MEDIAINDEX_H

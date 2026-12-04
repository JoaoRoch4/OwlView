// SPDX-License-Identifier: BSD-3-Clause

#ifndef STATEFILE_H
#define STATEFILE_H

#include <QByteArray>
#include <QObject>
#include <QStandardPaths>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <functional>

namespace owl::core {

/**
 * A JSON file in the app's data folder for state that changes often (the
 * playlist, the saved positions, the downloads), written off the GUI thread.
 * They lived in QSettings until 2026-10-18, whose every write rewrote the whole
 * settings file, playlist and all, and synced it to the flash (fdatasync) on
 * the GUI thread: with each thumbnail that came the app stalled, and Android
 * declared it not responding (ANR), its accessibility bridge waiting on that
 * thread. As the Image Board Helper batches its URL cache ("serialising the
 * cache on every swap would stutter the scroll"), a change here only marks the
 * file dirty. Within a second the owner's snapshot is taken on the GUI thread
 * (a copy of its state into plain structs, cheap) and handed to a thread of
 * its own, which serializes it (reflect-cpp, in the owner's Serializer) and
 * writes it (QSaveFile); the newest snapshot wins.
 */
class StateFile : public QObject {
  Q_OBJECT

 public:
  /**
   * Makes the file's bytes, on the writing thread: a copy of the state
   * travels inside it.
   */
  using Serializer = std::function<QByteArray()>;

  /**
   * name: the file's path in location ("playlist.json" in AppDataLocation;
   * the thumbnails' page table "thumbs/v3/facts.json" in CacheLocation, as
   * the app's cache).
   */
  explicit StateFile(const QString& name,
                     QStandardPaths::StandardLocation location =
                         QStandardPaths::AppDataLocation,
                     QObject* parent = nullptr);
  ~StateFile() override;

  bool exists() const;
  /** What the file holds (read once at start, on the GUI thread). */
  QByteArray load() const;
  /** Called on the GUI thread when the time comes to write. */
  void setSnapshot(std::function<Serializer()> snapshot);
  /** The state changed: written within a second. */
  void markDirty();
  /**
   * Written now, without waiting: the app leaving the screen (Android may
   * kill it then). Waiting there would put the GUI thread back on the disk.
   */
  void flush();
  /**
   * Written now and waited for: the migration from QSettings (the old copy
   * goes only once this one is on the disk) and the owner going away.
   */
  void flushAndWait();
  /**
   * The file couldn't be read: kept aside (the next write would replace it
   * with an empty state). The copy is `<name>.bad`.
   */
  void setAside();
  /**
   * The file readable and writable by its owner only (600): for secrets
   * (BoardLogins' keys and cookies).
   */
  void setPrivate(bool owner_only);

 private:
  void write();

  QString path_;
  bool private_ = false;
  std::function<Serializer()> snapshot_;
  bool dirty_ = false;
  QTimer timer_;
  QThreadPool pool_; /**< One thread: the writes in order. */
};

}  // namespace owl::core

#endif  // STATEFILE_H

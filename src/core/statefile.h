// SPDX-License-Identifier: BSD-3-Clause

#ifndef STATEFILE_H
#define STATEFILE_H

#include <QByteArray>
#include <QObject>
#include <QStandardPaths>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <chrono>
#include <functional>

namespace owl::core {

/**
 * A MessagePack file in the app's data folder for state that changes often (the
 * playlist, the saved positions, the downloads), written off the GUI thread.
 * They lived in QSettings until 2026-10-18, whose every write rewrote the whole
 * settings file, playlist and all, and synced it to the flash (fdatasync) on
 * the GUI thread: with each thumbnail that came the app stalled, and Android
 * declared it not responding (ANR), its accessibility bridge waiting on that
 * thread. As the Image Board Helper batches its URL cache ("serialising the
 * cache on every swap would stutter the scroll"), a change here only marks the
 * file dirty. Within a second the owner's snapshot is taken on the GUI thread
 * (a copy of its state into plain structs, cheap) and handed to a thread of
 * its own, which serializes it (owl::serial, in the owner's Serializer) and
 * writes it (owl::serial::writeFile: whole or not at all); the newest
 * snapshot wins.
 *
 * Since 2026-12-12 (the user: "Usa binario em vez de json") the file is
 * `<name>.bin`, MessagePack. The `<name>.json` the app wrote before is
 * read while no `.bin` exists (legacy()), once: the first write makes the
 * `.bin`, and the `.json` stays where it was, never moved nor removed.
 * statecodec.h reads and writes either.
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
   * name: the old JSON file's path in location ("playlist.json" in
   * AppDataLocation; the thumbnails' page table "thumbs/v3/facts.json" in
   * CacheLocation, as the app's cache). The file written is the same path
   * with ".bin" in place of ".json".
   */
  explicit StateFile(const QString& name,
                     QStandardPaths::StandardLocation location =
                         QStandardPaths::AppDataLocation,
                     QObject* parent = nullptr);
  ~StateFile() override;

  /** The `.bin`, or the old `.json`, is there. */
  bool exists() const;
  /**
   * What the file holds (read once at start, on the GUI thread): the
   * `.bin`'s bytes, or the old `.json`'s while there is no `.bin`.
   */
  QByteArray load() const;
  /** load() gives the old `.json`: no `.bin` was written yet. */
  bool legacy() const;
  /** Called on the GUI thread when the time comes to write. */
  void setSnapshot(std::function<Serializer()> snapshot);
  /**
   * How long changes gather before a write (a second unless set): longer for
   * a big file that changes all the time and can be made again (the
   * thumbnails' facts). flush() doesn't wait for it. Set before the first
   * markDirty().
   */
  void setWriteDelay(std::chrono::milliseconds delay);
  /** The state changed: written within the write delay. */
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
   * with an empty state). The `.bin` becomes `<name>.bin.bad`; an old
   * `.json` is never moved.
   */
  void setAside();
  /**
   * The file readable and writable by its owner only (600): for secrets
   * (BoardLogins' keys and cookies).
   */
  void setPrivate(bool owner_only);

 private:
  void write();

  QString path_;      /**< The `.bin`, written. */
  QString json_path_; /**< The old `.json`, only read. */
  bool private_ = false;
  std::function<Serializer()> snapshot_;
  bool dirty_ = false;
  QTimer timer_;
  QThreadPool pool_; /**< One thread: the writes in order. */
};

}  // namespace owl::core

#endif  // STATEFILE_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef STATEFILE_H
#define STATEFILE_H

#include <QByteArray>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <QVariant>
#include <functional>

// A JSON file in the app's data folder for state that changes often (the
// playlist, the saved positions, the downloads), written off the GUI thread.
// They lived in QSettings until 2026-10-18, whose every write rewrote the whole
// settings file, playlist and all, and synced it to the flash (fdatasync) on
// the GUI thread: with each thumbnail that came the app stalled, and Android
// declared it not responding (ANR), its accessibility bridge waiting on that
// thread. As the Image Board Helper batches its URL cache ("serialising the
// cache on every swap would stutter the scroll"), a change here only marks the
// file dirty. Within a second the owner's snapshot is taken on the GUI thread
// (a copy of its state into plain structs, cheap) and handed to a thread of
// its own, which serializes it (reflect-cpp, in the owner's Serializer) and
// writes it (QSaveFile); the newest snapshot wins.
class StateFile : public QObject {
  Q_OBJECT

 public:
  // Makes the file's bytes, on the writing thread: a copy of the state
  // travels inside it.
  using Serializer = std::function<QByteArray()>;

  // name: the file's name in AppDataLocation ("playlist.json").
  explicit StateFile(const QString& name, QObject* parent = nullptr);
  ~StateFile() override;

  bool exists() const;
  // What the file holds (read once at start, on the GUI thread).
  QByteArray load() const;
  // Called on the GUI thread when the time comes to write.
  void setSnapshot(std::function<Serializer()> snapshot);
  // The state changed: written within a second.
  void markDirty();
  // Written now and waited for: the app leaving the screen (Android may kill
  // it then) and the owner going away.
  void flush();

  // A value of the QSettings that held this state before, taken out of them
  // so they stay small (the migration); invalid when there is none.
  static QVariant takeSetting(QSettings& settings, const QString& key);

 private:
  void write();

  QString path_;
  std::function<Serializer()> snapshot_;
  bool dirty_ = false;
  QTimer timer_;
  QThreadPool pool_;  // One thread: the writes in order.
};

#endif  // STATEFILE_H

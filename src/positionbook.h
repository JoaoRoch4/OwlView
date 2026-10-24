// SPDX-License-Identifier: BSD-3-Clause

#ifndef POSITIONBOOK_H
#define POSITIONBOOK_H

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QUrl>

#include "statefile.h"

// Where each source was left, in ms, by its URL (positions.json through
// StateFile, written off the GUI thread a second after a change). Only the
// middle counts: the first 3 s and the last 5 s are the start. PlayerSession
// notes and reads them; the files follow renames, and a source no playlist
// holds any more is forgotten (forgetAllBut). Taken out of PlayerSession on
// 2026-10-24 so it can be tested without a media player.
class PositionBook : public QObject {
  Q_OBJECT

 public:
  // Comes back with the saved positions (and, once, those QSettings kept
  // before 2026-10-18).
  explicit PositionBook(QObject* parent = nullptr);

  // A source's key: its URL, fully encoded.
  static QString keyOf(const QUrl& source);
  // key after the file or folder old_path became new_path (itself when it
  // isn't under old_path).
  static QString movedKey(const QString& key, const QString& old_path,
                          const QString& new_path);

  // 0 when none is kept.
  qint64 at(const QString& key) const { return positions_.value(key, 0); }
  // At position_ms of duration_ms (≤ 0 when unknown); near either end it is
  // forgotten.
  void note(const QString& key, qint64 position_ms, qint64 duration_ms);
  // A file or folder renamed: the positions under from follow it to to.
  void move(const QUrl& from, const QUrl& to);
  // Forgets the sources not in sources (no playlist holds them).
  void forgetAllBut(const QSet<QUrl>& sources);
  // Written now, without waiting (the app leaving the screen).
  void flush() { file_.flush(); }

 private:
  QHash<QString, qint64> positions_;
  // After positions_: its last write reads them.
  StateFile file_;
};

#endif  // POSITIONBOOK_H

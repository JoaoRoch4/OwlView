// SPDX-License-Identifier: BSD-3-Clause

#ifndef HISTORYLIST_H
#define HISTORYLIST_H

#include <qqmlregistration.h>

#include <QList>
#include <QString>
#include <QUrl>
#include <functional>

#include "mediaentry.h"
#include "medialist.h"
#include "seendata.h"
#include "statefile.h"

namespace owl::library {

/**
 * What played, by itself, newest first: everything the player opened (files,
 * links, pictures), each once, in history.json. A list of its own: it knows
 * nothing of the playlists or the online list, nor where its records come
 * from (MediaLists hands them over). Up to kLimit entries; the bin empties
 * it.
 */
class HistoryList : public owl::library::MediaList {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("The app's one history: MediaLists makes it.")

 public:
  static constexpr int kLimit = 500;

  /** Reads history.json. */
  explicit HistoryList(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;

  int count() const override { return static_cast<int>(entries_.size()); }
  QString title() const override;
  bool reorderable() const override { return false; }
  bool clearable() const override { return true; }
  bool addable() const override { return false; }
  QUrl source(int row) const override;
  QString name(int row) const override;
  int indexOf(const QUrl& source) const override;
  QList<QUrl> sources() const override;
  int relocate(const QUrl& from, const QUrl& to) override;
  void removeAt(const QUrl& url) override;
  void remove(int row) override;
  void clear() override;
  void move(int /*from*/, int /*to*/) override {}

  /**
   * source played: on top, now; out of its old place if it was there (by
   * sources::keyOf), keeping its title when title is empty. Past kLimit the
   * oldest goes.
   */
  void record(const QUrl& source, const QString& title);
  /** What a link's page says it is: its title and length. */
  void describe(const QUrl& source, const QString& title, qint64 duration_ms,
                const QUrl& image);
  /**
   * Whether history.json was there when it was read (the migration seeds
   * only a history that never was).
   */
  bool hadFile() const { return had_file_; }
  /** The migration's entries, newest first; only into an empty history. */
  void seed(const QList<SavedSeen>& entries);
  /** Written now and waited for (the migration, the tests). */
  void flush();
  /**
   * The time record() stamps, in s since 1970 (the system clock by default).
   */
  void setClockForTesting(std::function<qint64()> now) {
    now_ = std::move(now);
  }

 private:
  /** ThumbService learnt the shapes or lengths of sources. */
  void factsChanged(const QList<QUrl>& sources);
  void changed();

  QList<owl::library::database::sources::Entry> entries_;
  QList<qint64> seen_at_; /**< Beside entries_, row for row. */
  bool had_file_ = false;
  std::function<qint64()> now_;
  /** Last: its destructor writes a last snapshot of the members above. */
  owl::core::StateFile state_;
};

}  // namespace owl::library

#endif  // HISTORYLIST_H

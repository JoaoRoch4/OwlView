// SPDX-License-Identifier: BSD-3-Clause

#ifndef ONLINELIST_H
#define ONLINELIST_H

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
 * The links watched without being downloaded (the Image Board Helper's
 * ▶ Media Player, a link pasted in, a YouTube link shared), newest first, kept
 * for good in online.json so none is lost: no limit, no bin, only an entry's
 * own menu takes it out. A list of its own: it knows nothing of the history
 * (which holds the same links, marked 🌐) or the playlists.
 */
class OnlineList : public owl::library::MediaList {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("The app's one online list: MediaLists makes it.")

 public:
  /** Reads online.json. */
  explicit OnlineList(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;

  int count() const override { return static_cast<int>(entries_.size()); }
  QString title() const override;
  bool reorderable() const override { return false; }
  bool clearable() const override { return false; }
  bool addable() const override { return false; }
  QUrl source(int row) const override;
  QString name(int row) const override;
  int indexOf(const QUrl& source) const override;
  QList<QUrl> sources() const override;
  int relocate(const QUrl& from, const QUrl& to) override;
  void removeAt(const QUrl& url) override;
  void remove(int row) override;
  void clear() override {}
  void move(int /*from*/, int /*to*/) override {}

  /**
   * A link played (anything else is ignored): on top, now; out of its old
   * place if it was there (by sources::keyOf), keeping its title when title is
   * empty.
   */
  void record(const QUrl& source, const QString& title);
  /** What a link's page says it is: its title and length. */
  void describe(const QUrl& source, const QString& title, qint64 duration_ms,
                const QUrl& image);
  /**
   * Whether online.json was there when it was read (the migration seeds
   * only a list that never was).
   */
  bool hadFile() const { return had_file_; }
  /** The migration's links, newest first; only into an empty list. */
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

#endif  // ONLINELIST_H

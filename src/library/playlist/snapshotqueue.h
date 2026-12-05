// SPDX-License-Identifier: BSD-3-Clause

#ifndef SNAPSHOTQUEUE_H
#define SNAPSHOTQUEUE_H

#include <qqmlregistration.h>

#include <QList>
#include <QString>
#include <QUrl>

#include "mediaentry.h"
#include "playlistdata.h"
#include "playqueue.h"

namespace owl::library::playlist {

/**
 * A list to play that no one sees as a tab: the history's or the online
 * list's entries as they were when one was tapped (the history moves an entry
 * to the top as it plays, and next must not skip), or a folder's files in
 * order. Saved as queue.json by MediaLists, so next goes on after a restart.
 * Its own rules, none shared with PlaylistModel.
 */
class SnapshotQueue : public owl::library::playlist::PlayQueue {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Made by PlayerSession for what it plays.")

 public:
  SnapshotQueue(const QList<QUrl>& sources, int current,
                QObject* parent = nullptr);

  /**
   * What plays when row of list is tapped in the drawer, a fixed list in
   * the order shown (its sort, PlaylistSearch::orderedSources): a copy of
   * order at the tapped entry, so next goes down the screen. None when the
   * list plays itself (a PlayQueue: a playlist) or order isn't the whole
   * list: PlayerSession then plays it as playFrom() does.
   */
  static SnapshotQueue* inOrder(const owl::library::MediaList* list, int row,
                                const QList<QUrl>& order,
                                QObject* parent = nullptr);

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

  int currentIndex() const override { return current_; }
  void setCurrentIndex(int index) override;
  int nextIndex() const override;
  int previousIndex() const override;
  int resumeIndex() const override;
  void setShuffle(bool shuffle) override { shuffle_ = shuffle; }
  void setLoop(bool loop) override { loop_ = loop; }
  void insertNext(const QList<QUrl>& sources) override;
  void describe(const QUrl& source, const QString& title, qint64 duration_ms,
                const QUrl& image) override;

  /**
   * The whole list comes (a folder listed in the background): its entries
   * become sources, the current one kept by its source; one sources lacks
   * goes first.
   */
  void fill(const QList<QUrl>& sources);

  SavedQueue snapshot() const;
  void restore(const SavedQueue& saved);

 signals:
  /** Entries, their order or the current one changed: MediaLists saves it. */
  void changed();

 private:
  /** ThumbService learnt the shapes or lengths of sources. */
  void factsChanged(const QList<QUrl>& sources);
  int randomOther() const;

  QList<owl::library::database::sources::Entry> entries_;
  int current_ = -1;
  bool shuffle_ = false;
  bool loop_ = false;
};

}  // namespace owl::library::playlist

#endif  // SNAPSHOTQUEUE_H

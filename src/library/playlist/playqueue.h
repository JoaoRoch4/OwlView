// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLAYQUEUE_H
#define PLAYQUEUE_H

#include <qqmlregistration.h>

#include <QList>
#include <QString>
#include <QUrl>

#include "medialist.h"

namespace owl::library::playlist {

/**
 * A list the player plays: a MediaList with a current entry and the rules for
 * what comes after it. A playlist plays itself; the history, the online list
 * and a folder play from a frozen copy (SnapshotQueue). PlayerSession knows
 * this and not which one it is.
 */
class PlayQueue : public owl::library::MediaList {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Made by the app: a playlist or a frozen list to play.")
  Q_PROPERTY(
      int currentIndex READ currentIndex NOTIFY currentIndexChanged FINAL)

 public:
  using owl::library::MediaList::MediaList;

  virtual int currentIndex() const = 0;
  virtual void setCurrentIndex(int index) = 0;
  /**
   * What plays after the current entry (also when it ends) or before it: a
   * random other entry with shuffle on, wrapping around with loop on; -1 for
   * nothing.
   */
  virtual int nextIndex() const = 0;
  virtual int previousIndex() const = 0;
  /**
   * Where playing it goes on: the current entry, else the one played last
   * (still there), else the first; -1 when empty.
   */
  virtual int resumeIndex() const = 0;
  virtual void setShuffle(bool shuffle) = 0;
  virtual void setLoop(bool loop) = 0;
  /** Right after the current entry, in their order ("Play next"). */
  virtual void insertNext(const QList<QUrl>& sources) = 0;
  /**
   * What a link's page says it is (LinkResolver): its title stands for the
   * name, and the length; image is its picture (for ThumbService).
   */
  virtual void describe(const QUrl& source, const QString& title,
                        qint64 duration_ms, const QUrl& image) = 0;

 signals:
  void currentIndexChanged();
  /**
   * The current entry was removed; currentIndex now points to the one that
   * took its place, or is -1 when the list is empty.
   */
  void currentRemoved();
};

}  // namespace owl::library::playlist

#endif  // PLAYQUEUE_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef NEIGHBOURS_H
#define NEIGHBOURS_H

#include <qqmlregistration.h>

#include <QList>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include "playqueue.h"

namespace owl::media::playback {

/**
 * The entries around the one on show, picked ahead of the swipe so the
 * player can warm them up (the user, 2026-12-20: "já pré-carrega a próxima
 * imagem ou vídeo para ela não ficar piscando quando você dá swipe"). A
 * picture is warmed up as itself, a video (or a link, a song) by its
 * thumbnail, which covers the frame until the first one decodes; an SVG not
 * at all (VectorImage draws it, cheaply). With shuffle on the queue answers
 * another entry each time it is asked, so the pick is kept and is what
 * takeNext() plays.
 */
class Neighbours : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("PlayerSession's.")
  /** The next entry, when it is a picture: to decode ahead. */
  Q_PROPERTY(QUrl nextPicture READ nextPicture NOTIFY changed FINAL)
  Q_PROPERTY(QUrl previousPicture READ previousPicture NOTIFY changed FINAL)
  /** The next entry's thumbnail, when it is not a picture. */
  Q_PROPERTY(QUrl nextCover READ nextCover NOTIFY changed FINAL)
  Q_PROPERTY(QUrl previousCover READ previousCover NOTIFY changed FINAL)

  /** Whether there is one, a song or an SVG too. */
  Q_PROPERTY(bool hasNext READ hasNext NOTIFY changed FINAL)
  Q_PROPERTY(bool hasPrevious READ hasPrevious NOTIFY changed FINAL)

 public:
  explicit Neighbours(QObject* parent = nullptr);

  /** The queue to follow; null for none. */
  void setQueue(owl::library::playlist::PlayQueue* queue);
  /** As the queue's: whether a pick is kept while the queue changes. */
  void setShuffle(bool shuffle);
  /** The queue's rules changed (shuffle, loop): picks again. */
  void repick();

  /**
   * What next() plays: the pick while it still names the entry warmed up,
   * else the queue's next one; -1 for none.
   */
  [[nodiscard]] int takeNext() const;
  [[nodiscard]] int takePrevious() const;

  [[nodiscard]] bool hasNext() const { return next_.index >= 0; }
  [[nodiscard]] bool hasPrevious() const { return previous_.index >= 0; }
  [[nodiscard]] QUrl nextPicture() const { return pictureOf(next_); }
  [[nodiscard]] QUrl previousPicture() const { return pictureOf(previous_); }
  [[nodiscard]] QUrl nextCover() const { return coverOf(next_); }
  [[nodiscard]] QUrl previousCover() const { return coverOf(previous_); }

 signals:
  void changed();

 private:
  /** An entry picked: where it was and what it was. */
  struct Pick {
    int index = -1;
    QUrl source;
  };

  /** The queue's rows moved: keeps a shuffled pick still there. */
  void refresh();
  /** The pick when it still names its entry and isn't the current one. */
  [[nodiscard]] bool holds(const Pick& pick) const;
  [[nodiscard]] Pick pickAt(int index) const;
  [[nodiscard]] static QUrl pictureOf(const Pick& pick);
  [[nodiscard]] static QUrl coverOf(const Pick& pick);
  void set(Pick next, Pick previous);

  QPointer<owl::library::playlist::PlayQueue> queue_;
  QList<QMetaObject::Connection> connections_;
  bool shuffle_ = false;
  Pick next_;
  Pick previous_;
};

}  // namespace owl::media::playback

#endif  // NEIGHBOURS_H

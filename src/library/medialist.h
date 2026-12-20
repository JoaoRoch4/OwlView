// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIALIST_H
#define MEDIALIST_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QUrl>

namespace owl::library {

/**
 * A list of media the drawer shows: a playlist, the history or the online
 * list, each a system of its own with its own file and rules. This holds no
 * state, only what every one of them answers, so the drawer, its search, the
 * item menu and the lists' owner know this and none of them.
 */
class MediaList : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Made by the app: a playlist, the history, the online list.")
  Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
  /** What the drawer's tab and header call it ("Playlist 1", "History"). */
  Q_PROPERTY(QString title READ title NOTIFY titleChanged FINAL)
  /**
   * What the drawer's header offers for it: sort and drag (reorderable),
   * the bin (clearable), "Add file" and "Add folder" (addable).
   */
  Q_PROPERTY(bool reorderable READ reorderable CONSTANT FINAL)
  Q_PROPERTY(bool clearable READ clearable CONSTANT FINAL)
  Q_PROPERTY(bool addable READ addable CONSTANT FINAL)

 public:
  /**
   * The drawer's sort (entryorder.h): a playlist reorders itself once
   * (PlaylistModel::sort), a fixed list keeps the order chosen
   * (PlaylistSearch). Not kByName: QML only reaches enum values that start
   * with a capital. ByDate and BySize: a local file's date modified and
   * size; ByType: videos, audio, pictures, then links; ByFolder: the
   * folder's path. What can't be known (a link's size) goes last.
   * ByRandom (the user, 2026-12-18: "melhora o sort também, que nem aparece
   * embaralhar aí"): a fixed list's "Scramble", a random order drawn once and
   * kept (PlaylistSearch's seed), as a playlist's shuffleOrder() is. Last in
   * the enum: the saved orders are its numbers.
   */
  enum SortKey {
    ByName,
    ByDuration,
    ByDate,
    BySize,
    ByType,
    ByFolder,
    ByRandom
  };
  Q_ENUM(SortKey)
  enum Role {
    kSourceRole = Qt::UserRole + 1,
    kNameRole,
    kIsMovieRole,
    kThumbnailRole, /**< image://thumb/… (ThumbService), at the size shown. */
    kDurationRole,  /**< In ms; -1 while unknown. */
    /**
     * The picture's shape, width / height (the thumbnail's, uncropped); 0
     * while unknown. The drawers' frames take it (TileLayout).
     */
    kAspectRole,
    /**
     * The file's extension in lower case ("mp4"), for the frame's corner;
     * "mp4" for a link too (README §15).
     */
    kExtRole,
    /** ItemKind::Video, Audio, Image (mediaKindOf), or Link for a page. */
    kKindRole,
    /** Not a file on the phone (sources::isLink): the history marks it 🌐. */
    kIsLinkRole,
  };

  using QAbstractListModel::QAbstractListModel;

  /** The same names in every list: the drawer's delegates read them. */
  QHash<int, QByteArray> roleNames() const final;

  virtual int count() const = 0;
  virtual QString title() const = 0;
  virtual bool reorderable() const = 0;
  virtual bool clearable() const = 0;
  virtual bool addable() const = 0;
  /**
   * Whether an entry can leave it (the item menu's "Remove from"): not the
   * device's, whose files are the list.
   */
  virtual bool removable() const { return true; }

  Q_INVOKABLE virtual QUrl source(int row) const = 0;
  /** The entry's name as the list shows it (a link's title, if known). */
  Q_INVOKABLE virtual QString name(int row) const = 0;
  /** The first entry for source; -1 if none. */
  Q_INVOKABLE virtual int indexOf(const QUrl& source) const = 0;
  virtual QList<QUrl> sources() const = 0;
  /**
   * Points the entries at from (a file, or anything in that folder) at to,
   * as after a rename; returns how many moved.
   */
  virtual int relocate(const QUrl& from, const QUrl& to) = 0;
  /** Removes the entries at url (a file, or anything in that folder). */
  virtual void removeAt(const QUrl& url) = 0;
  Q_INVOKABLE virtual void remove(int row) = 0;
  /** Empties it; nothing where it isn't clearable. */
  Q_INVOKABLE virtual void clear() = 0;
  /**
   * Moves the entry at from to to (both as they are before the move);
   * nothing where it isn't reorderable.
   */
  Q_INVOKABLE virtual void move(int from, int to) = 0;

 signals:
  void countChanged();
  void titleChanged();
};

}  // namespace owl::library

#endif  // MEDIALIST_H

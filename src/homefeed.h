// SPDX-License-Identifier: BSD-3-Clause

#ifndef HOMEFEED_H
#define HOMEFEED_H

#include <qqmlregistration.h>

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

#include "mediaindex.h"
#include "playlistlibrary.h"
#include "positionbook.h"

// The home screen's lists (HomeScreen.qml), from the phone's media
// (MediaIndex), the saved positions (PositionBook, PlayerSession's) and the
// playlists. Each item is a map {source, name, subtitle, thumbnail, aspect,
// durationMs, progress (0–1, or -1), isNew, kind, ext, chip}, already worded
// (chip: the length, else the file type, "MP4"); each folder {url, name,
// count, sizeBytes, summary ("12 files · 1.4 GB"), isNew}. The rules are simple
// ones, until real data says better (TODO.md):
// - Continue watching: the 20 sources noted last, "{mm:ss} left".
// - Recently added: the index's 20 newest, "Today", "Yesterday" or the date;
//   NEW on the two newest.
// - Recommended: up to 8 files with no position, first from the folders of
//   what is being watched (the ones after it by name, then the rest), then
//   the newest anywhere; the folder's name below.
// - Folders: those holding media, the one with the newest file first; NEW
//   when one has a file from the last 7 days with no position.
// The lists only change, and feedChanged only comes, when what they hold
// changes: each change makes QML lay a row out again.
class HomeFeed : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(PlaylistLibrary* library READ library WRITE setLibrary NOTIFY
                 libraryChanged FINAL)
  Q_PROPERTY(PositionBook* positions READ positions WRITE setPositions NOTIFY
                 positionsChanged FINAL)
  Q_PROPERTY(QVariantList continueWatching READ continueWatching NOTIFY
                 feedChanged FINAL)
  Q_PROPERTY(
      QVariantList recentlyAdded READ recentlyAdded NOTIFY feedChanged FINAL)
  Q_PROPERTY(QVariantList recommended READ recommended NOTIFY feedChanged FINAL)
  Q_PROPERTY(QVariantList folders READ folders NOTIFY feedChanged FINAL)
  Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged FINAL)
  // While the home screen shows: refresh() as it opens, and again each time
  // the app comes back to the screen (files added meanwhile).
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)

 public:
  // With the index main() made (MediaIndex::instance()), if any.
  explicit HomeFeed(QObject* parent = nullptr);

  PlaylistLibrary* library() const { return library_; }
  void setLibrary(PlaylistLibrary* library);
  PositionBook* positions() const { return positions_; }
  void setPositions(PositionBook* positions);
  void setIndex(MediaIndex* index);

  QVariantList continueWatching() const { return continue_watching_; }
  QVariantList recentlyAdded() const { return recently_added_; }
  QVariantList recommended() const { return recommended_; }
  QVariantList folders() const { return folders_; }
  bool scanning() const { return scanning_; }
  bool active() const { return active_; }
  void setActive(bool active);

  // The files of folder (a folders() url), newest first, dated.
  Q_INVOKABLE QVariantList folder(const QUrl& folder) const;
  // The media whose name holds text, whatever its case: the index's, then
  // the playlists' not found there, each source once; all of them (500 at
  // most) for blank text, as the search opens.
  Q_INVOKABLE QVariantList search(const QString& text) const;
  // A playlist's line on the home screen: "3 items · 12:04" (no length
  // while none is known).
  Q_INVOKABLE QString playlistSummary(int count, qint64 duration_ms) const;
  // The lists again (the positions may have moved), and the folders walked
  // again unless they were less than 30 s ago and found something.
  Q_INVOKABLE void refresh();

  // "Today", "Yesterday", "Oct 21", or "Dec 31, 2025" in another year.
  static QString dayText(const QDate& day, const QDate& today);
  // "03:59", or "1:02:03" past an hour.
  static QString clock(qint64 ms);
  // "640 MB", or "1.4 GB" from 1024 MB on, as the design's; "218 KB" under
  // a megabyte.
  static QString sizeText(qint64 bytes);

  void setNowForTesting(const QDateTime& now);

 signals:
  void libraryChanged();
  void positionsChanged();
  void feedChanged();
  void scanningChanged();
  void activeChanged();

 private:
  // The index walked: its media, by folder.
  void indexChanged();
  // Every list from what is known now; feedChanged if one changed.
  void rebuild();
  // ThumbService learnt lengths or shapes: the lists again if they show one.
  void factsChanged(const QList<QUrl>& sources);
  void setScanning(bool scanning);
  bool hasPosition(const QUrl& source) const;
  // What a source is called: its playlist name (a link's title) if a
  // playlist holds it, else its file name.
  QString nameFor(const QUrl& source) const;
  QVariantMap item(const QUrl& source, const QString& name,
                   const QString& subtitle) const;
  QVariantMap item(const IndexedMedia& medium, const QString& subtitle) const;

  QPointer<PlaylistLibrary> library_;
  QPointer<PositionBook> positions_;
  QPointer<MediaIndex> index_;
  QMetaObject::Connection index_connection_;
  std::function<QDateTime()> now_;
  QDateTime last_walk_;  // When refresh() last asked for one.
  bool scanning_ = false;
  bool active_ = false;

  QList<IndexedMedia> media_;             // The index's, newest first.
  QHash<QString, QList<int>> by_folder_;  // Rows of media_, newest first.
  QStringList folder_order_;              // Newest file first.
  QSet<QString> listed_;  // The keys of what the lists show (facts).

  QVariantList continue_watching_;
  QVariantList recently_added_;
  QVariantList recommended_;
  QVariantList folders_;
};

#endif  // HOMEFEED_H

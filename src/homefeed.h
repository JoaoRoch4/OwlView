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
#include <QSettings>
#include <QString>
#include <QUrl>
#include <functional>

#include "mediaindex.h"
#include "mediakind.h"
#include "playlistlibrary.h"
#include "positionbook.h"
#include "tilelayout.h"

// A medium on the home screen, as QML reads it (homeItem), already worded:
// chip is the length, else the file type ("MP4"); progress is 0–1, or -1
// with no position; kind is ItemKind's Video, Audio, Image or Link.
struct HomeItem {
  Q_GADGET
  QML_VALUE_TYPE(homeItem)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QUrl source MEMBER source FINAL)
  Q_PROPERTY(QString name MEMBER name FINAL)
  Q_PROPERTY(QString subtitle MEMBER subtitle FINAL)
  Q_PROPERTY(QUrl thumbnail MEMBER thumbnail FINAL)
  Q_PROPERTY(double aspect MEMBER aspect FINAL)
  Q_PROPERTY(qint64 durationMs MEMBER duration_ms FINAL)
  Q_PROPERTY(double progress MEMBER progress FINAL)
  Q_PROPERTY(bool isNew MEMBER is_new FINAL)
  Q_PROPERTY(ItemKind::Kind kind MEMBER kind FINAL)
  Q_PROPERTY(QString ext MEMBER ext FINAL)
  Q_PROPERTY(QString chip MEMBER chip FINAL)

 public:
  QUrl source;
  QString name;
  QString subtitle;
  QUrl thumbnail;
  double aspect = 0;
  qint64 duration_ms = -1;
  double progress = -1;
  bool is_new = false;
  ItemKind::Kind kind = ItemKind::None;
  QString ext;
  QString chip;

  friend bool operator==(const HomeItem&, const HomeItem&) = default;
};

// A folder holding media, as QML reads it (homeFolder): summary is "12 files
// · 1.4 GB"; isNew when it has a file from the last 7 days with no position.
// No url: none (a value type can't be null).
struct HomeFolder {
  Q_GADGET
  QML_VALUE_TYPE(homeFolder)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QUrl url MEMBER url FINAL)
  Q_PROPERTY(QString name MEMBER name FINAL)
  Q_PROPERTY(int count MEMBER count FINAL)
  Q_PROPERTY(qint64 sizeBytes MEMBER size_bytes FINAL)
  Q_PROPERTY(QString summary MEMBER summary FINAL)
  Q_PROPERTY(bool isNew MEMBER is_new FINAL)

 public:
  QUrl url;
  QString name;
  int count = 0;
  qint64 size_bytes = 0;
  QString summary;
  bool is_new = false;

  friend bool operator==(const HomeFolder&, const HomeFolder&) = default;
};

// The home screen's lists (HomeScreen.qml), from the phone's media
// (MediaIndex), the saved positions (PositionBook, PlayerSession's) and the
// playlists, as HomeItem and HomeFolder. The rules are simple ones, until
// real data says better (TODO.md):
// - Continue watching: the 20 sources noted last, "{mm:ss} left".
// - Recently added: the index's 20 newest, "Today", "Yesterday" or the date;
//   NEW on the two newest.
// - Recommended: up to 8 files with no position, first from the folders of
//   what is being watched (the ones after it by name, then the rest), then
//   the newest anywhere; the folder's name below.
// - Folders: those holding media, the one with the newest file first; NEW
//   when one has a file from the last 7 days with no position.
// The lists only change, and feedChanged only comes, when what they hold
// changes (or the order, sortBy): each change makes QML lay a row out again.
class HomeFeed : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(PlaylistLibrary* library READ library WRITE setLibrary NOTIFY
                 libraryChanged FINAL)
  Q_PROPERTY(PositionBook* positions READ positions WRITE setPositions NOTIFY
                 positionsChanged FINAL)
  Q_PROPERTY(QList<HomeItem> continueWatching READ continueWatching NOTIFY
                 feedChanged FINAL)
  Q_PROPERTY(
      QList<HomeItem> recentlyAdded READ recentlyAdded NOTIFY feedChanged FINAL)
  Q_PROPERTY(
      QList<HomeItem> recommended READ recommended NOTIFY feedChanged FINAL)
  Q_PROPERTY(QList<HomeFolder> folders READ folders NOTIFY feedChanged FINAL)
  Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged FINAL)
  // While the home screen shows: refresh() as it opens, and again each time
  // the app comes back to the screen (files added meanwhile).
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
  // The order of Folders, a folder's files and the search (sortBy), as the
  // drawers' sort menus; kept for the next run.
  Q_PROPERTY(SortKey sortKey READ sortKey NOTIFY sortChanged FINAL)
  Q_PROPERTY(bool ascending READ ascending NOTIFY sortChanged FINAL)
  // How a folder's files and the search show, as the drawers' view button:
  // Masonry one big tile across, Double two, List lines; kept.
  Q_PROPERTY(TileLayout::ViewMode view READ view WRITE setView NOTIFY
                 viewChanged FINAL)

 public:
  // Not kByName: QML only reaches enum values that start with a capital.
  // ByDate is the newest file's for a folder; ByType the kind, then the
  // extension (folders by name). Scrambled: a random order, new at each
  // sortBy. What can't be known (a link's date or size) goes last.
  enum SortKey { ByName, ByDate, BySize, ByType, Scrambled };
  Q_ENUM(SortKey)

  // With the index main() made (MediaIndex::instance()), if any.
  explicit HomeFeed(QObject* parent = nullptr);

  PlaylistLibrary* library() const { return library_; }
  void setLibrary(PlaylistLibrary* library);
  PositionBook* positions() const { return positions_; }
  void setPositions(PositionBook* positions);
  void setIndex(MediaIndex* index);

  QList<HomeItem> continueWatching() const { return continue_watching_; }
  QList<HomeItem> recentlyAdded() const { return recently_added_; }
  QList<HomeItem> recommended() const { return recommended_; }
  QList<HomeFolder> folders() const { return folders_; }
  bool scanning() const { return scanning_; }
  bool active() const { return active_; }
  void setActive(bool active);
  SortKey sortKey() const { return sort_; }
  bool ascending() const { return ascending_; }
  TileLayout::ViewMode view() const { return view_; }
  void setView(TileLayout::ViewMode view);

  // The order, kept (QSettings home/sort, home/ascending). The enum named
  // with its class: QML's compiler resolves the signature as written.
  Q_INVOKABLE void sortBy(HomeFeed::SortKey key, bool ascending);
  // Masonry, Double, List, then Masonry again (a tap on the view button).
  Q_INVOKABLE void nextView();

  // The files of folder (a folders() url), newest first, dated.
  Q_INVOKABLE QList<HomeItem> folder(const QUrl& folder) const;
  // The media whose name holds text, whatever its case: the index's, then
  // the playlists' not found there, each source once; all of them (500 at
  // most) for blank text, as the search opens.
  Q_INVOKABLE QList<HomeItem> search(const QString& text) const;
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
  // The order changed (feedChanged comes too: folder() and search() answer
  // in it now).
  void sortChanged();
  void viewChanged();

 private:
  // The index walked: its media, by folder.
  void indexChanged();
  // Every list from what is known now; feedChanged if one changed, or
  // always with announce (a new order: folder() and search() answer anew).
  void rebuild(bool announce = false);
  // ThumbService learnt lengths or shapes: the lists again if they show one.
  void factsChanged(const QList<QUrl>& sources);
  void setScanning(bool scanning);
  bool hasPosition(const QUrl& source) const;
  // What a source is called: its playlist name (a link's title) if a
  // playlist holds it, else its file name.
  QString nameFor(const QUrl& source) const;
  HomeItem item(const QUrl& source, const QString& name,
                const QString& subtitle) const;
  HomeItem item(const IndexedMedia& medium, const QString& subtitle) const;
  // A file the sort orders: its item and what it sorts by (no date and a
  // size of -1 for one only a playlist holds, as a link).
  struct Sortable {
    HomeItem item;
    QDateTime modified;
    qint64 size = -1;
  };
  QList<HomeItem> sorted(QList<Sortable> files) const;
  void sortFolders(QList<HomeFolder>& folders) const;

  QPointer<PlaylistLibrary> library_;
  QPointer<PositionBook> positions_;
  QPointer<MediaIndex> index_;
  QMetaObject::Connection index_connection_;
  std::function<QDateTime()> now_;
  QDateTime last_walk_;  // When refresh() last asked for one.
  bool scanning_ = false;
  bool active_ = false;
  QSettings settings_;
  SortKey sort_ = ByDate;
  bool ascending_ = false;  // Newest first, as before the sort menu.
  quint32 scramble_seed_ = 0;
  TileLayout::ViewMode view_ = TileLayout::Double;

  QList<IndexedMedia> media_;             // The index's, newest first.
  QHash<QString, QList<int>> by_folder_;  // Rows of media_, newest first.
  QStringList folder_order_;              // Newest file first.
  QSet<QString> listed_;  // The keys of what the lists show (facts).

  QList<HomeItem> continue_watching_;
  QList<HomeItem> recently_added_;
  QList<HomeItem> recommended_;
  QList<HomeFolder> folders_;
};

#endif  // HOMEFEED_H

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

#include "homeitems.h"
#include "homestream.h"
#include "mediaindex.h"
#include "mediakind.h"
#include "medialists.h"
#include "positionbook.h"
#include "searchscore.h"
#include "tilelayout.h"
#include "viewmodes.h"

namespace owl::library::search {
class SearchService;
}  // namespace owl::library::search

namespace owl::library::home {

/**
 * The home screen's lists (HomeScreen.qml), from the phone's media
 * (MediaIndex), the saved positions (PositionBook, PlayerSession's) and the
 * playlists, as HomeItem and HomeFolder. The rules are simple ones, until
 * real data says better (TODO.md):
 * - Continue watching: the 20 sources noted last, "{mm:ss} left".
 * - Recently added: the index's 20 newest, "Today", "Yesterday" or the date;
 *   NEW on the two newest.
 * - Recommended: up to 8 files with no position, first from the folders of
 *   what is being watched (the ones after it by name, then the rest), then
 *   the newest anywhere; the folder's name below.
 * - Folders: those holding media, the one with the newest file first; NEW
 *   when one has a file from the last 7 days with no position.
 * The lists only change, and feedChanged only comes, when what they hold
 * changes (or the order, sortBy): each change makes QML lay a row out again.
 */
class HomeFeed : public QObject {
  Q_OBJECT
  QML_ELEMENT
  /** Every list (MediaLists): the playlists, the history, the online list. */
  Q_PROPERTY(owl::library::MediaLists* lists READ lists WRITE setLists NOTIFY
                 listsChanged FINAL)
  Q_PROPERTY(owl::library::home::PositionBook* positions READ positions WRITE
                 setPositions NOTIFY positionsChanged FINAL)
  Q_PROPERTY(QList<owl::library::home::HomeItem> continueWatching READ
                 continueWatching NOTIFY feedChanged FINAL)
  Q_PROPERTY(QList<owl::library::home::HomeItem> recentlyAdded READ
                 recentlyAdded NOTIFY feedChanged FINAL)
  Q_PROPERTY(QList<owl::library::home::HomeItem> recommended READ recommended
                 NOTIFY feedChanged FINAL)
  Q_PROPERTY(QList<owl::library::home::HomeFolder> folders READ folders NOTIFY
                 feedChanged FINAL)
  Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged FINAL)
  /**
   * While the home screen shows: refresh() as it opens, and again each time
   * the app comes back to the screen (files added meanwhile).
   */
  Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)
  /**
   * The order of Folders, a folder's files and the search (sortBy), as the
   * drawers' sort menus; kept for the next run.
   */
  Q_PROPERTY(SortKey sortKey READ sortKey NOTIFY sortChanged FINAL)
  Q_PROPERTY(bool ascending READ ascending NOTIFY sortChanged FINAL)
  /**
   * How the lists show (ViewMenu, as the drawers'): Masonry whole pictures
   * in columns, Square equal cropped squares, Double two tiles a row, List
   * lines; kept. The old One column and Two columns (Single, Two) are the
   * masonry's columns since 2026-12-15: setView() takes them so.
   */
  Q_PROPERTY(owl::presentation::ui::TileLayout::ViewMode view READ view WRITE
                 setView NOTIFY viewChanged FINAL)
  /**
   * The masonry's columns chosen (the user, 2026-12-15: "o mosaico põe um
   * combo de quantas colunas vai aparecer"): 0 is Auto, as many as the width
   * holds, or 1 to 4; kept.
   */
  Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged
                 FINAL)
  /**
   * The screen stands upright (portrait), as the home screen says: 2 to 4
   * columns only then (the user's request, 2026-12-05: "o modo de duas
   * colunas apenas se estiver em modo vertical"); on its side they show as
   * Auto, kept for upright again. One column stays one.
   */
  Q_PROPERTY(
      bool upright READ upright WRITE setUpright NOTIFY uprightChanged FINAL)
  /** The view puts whole pictures in columns (Masonry). */
  Q_PROPERTY(bool masonry READ masonry NOTIFY viewChanged FINAL)
  /**
   * The masonry's columns laid out, the same on every screen (the user,
   * 2026-12-05: "tem que encaixar em todos os aparelhos"): columns, but Auto
   * (0) for 2 to 4 on its side (MasonryLayout::fixedColumns).
   */
  Q_PROPERTY(int masonryColumns READ masonryColumns NOTIFY
                 masonryColumnsChanged FINAL)
  /** The views it offers, for the view menu (ViewMenu.qml). */
  Q_PROPERTY(owl::presentation::ui::ViewModes* views READ views CONSTANT FINAL)
  /**
   * The masonry's tiles (Masonry and One column) named over their picture,
   * by the "i" beside the view button (the user's request, 2026-11-18:
   * Recommended's tiles had no title); off by default, as the Image Board
   * Helper's feed; kept.
   */
  Q_PROPERTY(bool names READ names WRITE setNames NOTIFY namesChanged FINAL)
  /**
   * The tiles bare, by the eye beside the "i" (the user, 2026-12-15: "um
   * botão de olho que oculta os controles e coisas na thumbs"): only the
   * pictures, without the ⋮, the length, NEW, the progress line and the
   * name over them; off by default; kept.
   */
  Q_PROPERTY(bool bare READ bare WRITE setBare NOTIFY bareChanged FINAL)
  /**
   * The lists that grow as they are scrolled (HomeStream, 2026-10-25, the
   * user's "scroll infinito"), each in the order asked: For you's every
   * medium (allMedia), the folders (folderList), the files of the folder
   * showFolder() opened (folderFiles) and what searchFor() found
   * (searchResults). Recommended too (recommendedStream), for its masonry
   * and its one column: a few tiles, all on its first page.
   */
  Q_PROPERTY(
      owl::library::home::HomeStream* allMedia READ allMedia CONSTANT FINAL)
  Q_PROPERTY(
      owl::library::home::HomeStream* folderList READ folderList CONSTANT FINAL)
  Q_PROPERTY(owl::library::home::HomeStream* folderFiles READ folderFiles
                 CONSTANT FINAL)
  Q_PROPERTY(owl::library::home::HomeStream* searchResults READ searchResults
                 CONSTANT FINAL)
  Q_PROPERTY(owl::library::home::HomeStream* recommendedStream READ
                 recommendedStream CONSTANT FINAL)
  /**
   * How many of searchResults' first media a term met by the title (the
   * first group; the rest only by their tags): the two headers.
   */
  Q_PROPERTY(
      int titleMatches READ titleMatches NOTIFY searchResultsChanged FINAL)
  /**
   * The search's kind filter: "" any, "image", "video", "gif" or
   * "animated" (GIFs and videos too), as MediaDb::kindOf() names them.
   */
  Q_PROPERTY(QString searchKind READ searchKind WRITE setSearchKind NOTIFY
                 searchKindChanged FINAL)
  /**
   * The fewest of the search's terms a medium must meet (the Image Board
   * Helper's minimum score, as a count of terms); 1 at least, or 0
   * (SearchQuery::kLiteral) for the text exactly as typed, one term.
   */
  Q_PROPERTY(
      int minTerms READ minTerms WRITE setMinTerms NOTIFY minTermsChanged FINAL)

 public:
  /**
   * Not kByName: QML only reaches enum values that start with a capital.
   * ByDate is the newest file's for a folder; ByType the kind, then the
   * extension (folders by name). Scrambled: a random order, new at each
   * sortBy. What can't be known (a link's date or size) goes last.
   */
  enum SortKey { ByName, ByDate, BySize, ByType, Scrambled };
  Q_ENUM(SortKey)

  /** With the index main() made (MediaIndex::instance()), if any. */
  explicit HomeFeed(QObject* parent = nullptr);

  owl::library::MediaLists* lists() const { return lists_; }
  void setLists(owl::library::MediaLists* lists);
  PositionBook* positions() const { return positions_; }
  void setPositions(PositionBook* positions);
  void setIndex(owl::library::database::MediaIndex* index);

  QList<HomeItem> continueWatching() const { return continue_watching_; }
  QList<HomeItem> recentlyAdded() const { return recently_added_; }
  QList<HomeItem> recommended() const { return recommended_; }
  QList<HomeFolder> folders() const { return folders_; }
  bool scanning() const { return scanning_; }
  bool active() const { return active_; }
  void setActive(bool active);
  SortKey sortKey() const { return sort_; }
  bool ascending() const { return ascending_; }
  owl::presentation::ui::TileLayout::ViewMode view() const { return view_; }
  void setView(owl::presentation::ui::TileLayout::ViewMode view);
  int columns() const { return columns_; }
  void setColumns(int columns);
  bool upright() const { return upright_; }
  void setUpright(bool upright);
  bool masonry() const;
  int masonryColumns() const;
  owl::presentation::ui::ViewModes* views() const { return views_; }
  bool names() const { return names_; }
  void setNames(bool names);
  bool bare() const { return bare_; }
  void setBare(bool bare);
  HomeStream* allMedia() const { return all_media_; }
  HomeStream* folderList() const { return folder_list_; }
  HomeStream* folderFiles() const { return folder_files_; }
  HomeStream* searchResults() const { return search_results_; }
  HomeStream* recommendedStream() const { return recommended_stream_; }
  int titleMatches() const { return title_matches_; }
  QString searchKind() const { return search_kind_; }
  void setSearchKind(const QString& kind);
  int minTerms() const { return min_terms_; }
  void setMinTerms(int count);

  /**
   * folderFiles holds folder's files (a folders() url) from now on, kept in
   * order as the feed changes; an empty url lets go of it.
   */
  Q_INVOKABLE void showFolder(const QUrl& folder);
  /**
   * searchResults holds what text finds, kept in order; endSearch() lets
   * go of it. At once what search(text) finds by the name; then, when the
   * database answers (SearchService, away from the GUI thread), the media
   * a term met by the title first, then those met by their tags alone,
   * more terms met first and the sort menu between equals, the names
   * search() finds and the database didn't at the end of the first group.
   * Blank text, or exclusions alone, keeps every medium (search("")).
   */
  Q_INVOKABLE void searchFor(const QString& text);
  Q_INVOKABLE void endSearch();

  /**
   * The order, kept (QSettings home/sort, home/ascending). The enum named
   * with its class: QML's compiler resolves the signature as written.
   */
  Q_INVOKABLE void sortBy(owl::library::home::HomeFeed::SortKey key,
                          bool ascending);
  /**
   * Masonry, Square, Double, List, then Masonry again (a tap on the view
   * button; ViewModes::next).
   */
  Q_INVOKABLE void nextView();

  /** The files of folder (a folders() url), newest first, dated. */
  Q_INVOKABLE QList<owl::library::home::HomeItem> folder(
      const QUrl& folder) const;
  /**
   * The media whose name holds text, whatever its case: the index's, then
   * the lists' not found there, each source once; all of them (500 at
   * most) for blank text, as the search opens.
   */
  Q_INVOKABLE QList<owl::library::home::HomeItem> search(
      const QString& text) const;
  /**
   * A playlist's line on the home screen: "3 items · 12:04" (no length
   * while none is known).
   */
  Q_INVOKABLE QString playlistSummary(int count, qint64 duration_ms) const;
  /**
   * The lists again (the positions may have moved), and the folders walked
   * again unless they were less than 30 s ago and found something.
   */
  Q_INVOKABLE void refresh();
  /**
   * The folders walked again now: a file was renamed, moved or deleted
   * (the home screen's item menu).
   */
  Q_INVOKABLE void rescan();

  /** "Today", "Yesterday", "Oct 21", or "Dec 31, 2025" in another year. */
  static QString dayText(const QDate& day, const QDate& today);
  /** "03:59", or "1:02:03" past an hour. */
  static QString clock(qint64 ms);
  /**
   * "640 MB", or "1.4 GB" from 1024 MB on, as the design's; "218 KB" under
   * a megabyte.
   */
  static QString sizeText(qint64 bytes);

  void setNowForTesting(const QDateTime& now);

 signals:
  void listsChanged();
  void positionsChanged();
  void feedChanged();
  void scanningChanged();
  void activeChanged();
  /**
   * The order changed (feedChanged comes too: folder() and search() answer
   * in it now).
   */
  void sortChanged();
  void viewChanged();
  void columnsChanged();
  void uprightChanged();
  void masonryColumnsChanged();
  void namesChanged();
  void bareChanged();
  /** searchResults changed, and titleMatches with it. */
  void searchResultsChanged();
  void searchKindChanged();
  void minTermsChanged();

 private:
  /** The index walked: its media, by folder. */
  void indexChanged();
  /** Whether rebuild() makes the streams again or leaves them. */
  enum class Streams {
    kRemake, /**< The open folder and the search; All media if stale. */
    kKeep,   /**< As they are (only the short lists and the folders). */
  };
  /**
   * Every list from what is known now; feedChanged if one changed, or
   * always with announce (a new order: folder() and search() answer anew).
   */
  void rebuild(bool announce = false, Streams streams = Streams::kRemake);
  /**
   * ThumbService learnt lengths or shapes: their rows in the streams, in
   * place; the short lists again if they show one.
   */
  void factsChanged(const QList<QUrl>& sources);
  /** entry with the length and shape ThumbService knows now. */
  static HomeItem withFacts(const HomeItem& entry);
  void setScanning(bool scanning);
  bool hasPosition(const QUrl& source) const;
  /**
   * What a source is called: the name a list gives it (a link's title) if
   * one holds it, else its file name.
   */
  QString nameFor(const QUrl& source) const;
  HomeItem item(const QUrl& source, const QString& name,
                const QString& subtitle) const;
  HomeItem item(const owl::library::database::IndexedMedia& medium,
                const QString& subtitle) const;
  /**
   * A file the sort orders: its item and what it sorts by (no date and a
   * size of -1 for one only a playlist holds, as a link).
   */
  struct Sortable {
    HomeItem item;
    QDateTime modified;
    qint64 size = -1;
  };
  QList<HomeItem> sorted(QList<Sortable> files) const;
  void sortFolders(QList<HomeFolder>& folders) const;
  /**
   * The streams from what is known now; returns the sources they show (the
   * facts that would change them).
   */
  QSet<QString> updateStreams(const QList<HomeFolder>& folders,
                              Streams streams);
  /** ThumbService asked for the facts of what a stream shows. */
  void wantShown(const HomeStream* stream) const;
  /** searchResults from the database's last answer and search(). */
  void composeSearch();
  /** The search asked of the database again (SearchService). */
  void askDatabase();
  void databaseFound(const QList<owl::library::search::Scored>& results,
                     const QStringList& excluded);

  QPointer<owl::library::MediaLists> lists_;
  QPointer<PositionBook> positions_;
  QPointer<owl::library::database::MediaIndex> index_;
  QMetaObject::Connection index_connection_;
  std::function<QDateTime()> now_;
  QDateTime last_walk_; /**< When refresh() last asked for one. */
  bool scanning_ = false;
  bool active_ = false;
  QSettings settings_; /**< Read once: SettingsWriter writes. */
  SortKey sort_ = ByDate;
  bool ascending_ = false; /**< Newest first, as before the sort menu. */
  quint32 scramble_seed_ = 0;
  owl::presentation::ui::TileLayout::ViewMode view_ =
      owl::presentation::ui::TileLayout::Double;
  int columns_ = 0;     /**< Auto. */
  bool upright_ = true; /**< A phone's usual, until the screen says. */
  owl::presentation::ui::ViewModes* views_ = nullptr; /**< Its child. */
  bool names_ = false;
  bool bare_ = false;

  QList<owl::library::database::IndexedMedia>
      media_;                            /**< The index's, newest first. */
  QHash<QString, QList<int>> by_folder_; /**< Rows of media_, newest first. */
  QStringList folder_order_;             /**< Newest file first. */
  QSet<QString> listed_; /**< The keys of what the lists show (facts). */
  /**
   * all_media_ to be made again: new media or a new order. A fact changes
   * its rows in place, and a walk that found the same files leaves it: made
   * on each, it held the GUI thread for a frame or more per thousand files
   * on the phone.
   */
  bool all_stale_ = true;

  QList<HomeItem> continue_watching_;
  QList<HomeItem> recently_added_;
  QList<HomeItem> recommended_;
  QList<HomeFolder> folders_;
  HomeStream* all_media_;
  HomeStream* folder_list_;
  HomeStream* folder_files_;
  HomeStream* search_results_;
  HomeStream* recommended_stream_;
  QUrl open_folder_;    /**< showFolder()'s; empty for none. */
  QString search_text_; /**< searchFor()'s. */
  bool searching_ = false;
  owl::library::search::SearchService* search_service_;
  /** The database's answer to search_text_; empty until it comes. */
  QList<owl::library::search::Scored> found_;
  /** The paths the search's `-` terms exclude by a tag (the database's). */
  QSet<QString> excluded_paths_;
  int title_matches_ = 0;
  QString search_kind_;
  int min_terms_ = 1;
};

}  // namespace owl::library::home

#endif  // HOMEFEED_H

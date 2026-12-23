// SPDX-License-Identifier: BSD-3-Clause

#ifndef FILEBROWSER_H
#define FILEBROWSER_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QFileSystemWatcher>
#include <QHash>
#include <QList>
#include <QModelIndex>
#include <QSet>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVariant>

#include "documents.h"
#include "mediakind.h"
#include "searchquery.h"
#include "tagscope.h"
#include "thumbservice.h"
#include "viewtops.h"
#include "volumes.h"

namespace owl::storage {

/**
 * A place of the file browser's chips, as QML reads it (browserPlace): the
 * storage or one of its usual folders by name and URL, or Termux, whose URL
 * is the tree granted (empty until then).
 */
struct BrowserPlace {
  Q_GADGET
  QML_VALUE_TYPE(browserPlace)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString name MEMBER name FINAL)
  Q_PROPERTY(QUrl url MEMBER url FINAL)
  Q_PROPERTY(bool termux MEMBER termux FINAL)

 public:
  QString name;
  QUrl url;
  bool termux = false;

  friend bool operator==(const BrowserPlace&, const BrowserPlace&) = default;
};

/**
 * The phone's folders and the files the app opens (videos, audio, pictures),
 * for the in-app file browser that replaces Android's pickers, slow to open.
 * A flat list for the drawer's frames (TileLayout): the folder on show, with
 * the folders in it opened in place, their files right under them, one depth
 * further in. Folders come first, then the files in the order chosen.
 *
 * A folder is a local path or a content:// tree that Android's folder picker
 * granted for good: the "Termux" place is Termux's home, through Termux's own
 * documents provider (com.termux.documents), the only way an app reaches it
 * without root (another app's files are private; Shizuku's shell can't read
 * them either). The first tap on it opens the picker at that folder
 * (TreePicker.kt); the grant is found again in the persisted URI
 * permissions. Listings run on worker threads, a content tree in one
 * ContentResolver query per folder; local folders are watched and listed again
 * when they change.
 *
 * On Android local folders need the gallery's permissions (READ_MEDIA_*,
 * asked at start) or "All files access": until then hasAccess is false for
 * them and requestAccess() asks for the first. An SD card or a USB drive
 * (volumes.h) is a place while it is plugged in, and a USB drive's files take
 * "All files access". "All files access" is asked
 * only when an action needs it (FileActions: openAllFilesAccess()). The
 * Termux place needs no such access.
 */
class FileBrowser : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QString folderName READ folderName NOTIFY folderChanged FINAL)
  /** A file URL, or a content:// tree document. */
  Q_PROPERTY(QUrl folderUrl READ folderUrl NOTIFY folderChanged FINAL)
  Q_PROPERTY(bool canGoUp READ canGoUp NOTIFY folderChanged FINAL)
  /**
   * The storage, the cards and drives plugged in, the storage's usual folders
   * that exist, and Termux.
   */
  Q_PROPERTY(QList<owl::storage::BrowserPlace> places READ places NOTIFY
                 placesChanged FINAL)
  /** The place the folder on show is in (an index of places), or -1. */
  Q_PROPERTY(int place READ place NOTIFY placeChanged FINAL)
  /** Whether the folder on show can be listed (see the class comment). */
  Q_PROPERTY(bool hasAccess READ hasAccess NOTIFY hasAccessChanged FINAL)
  /**
   * "All files access" is given, but the USB drive on show stays closed to
   * the app until it starts again: Android gives the group that reads one
   * only to a process that starts with the access.
   */
  Q_PROPERTY(bool needsRestart READ needsRestart NOTIFY hasAccessChanged FINAL)
  /**
   * The card or drive on show stays closed though the app has all it can
   * have: neither the access nor a restart would open it.
   */
  Q_PROPERTY(bool driveRefused READ driveRefused NOTIFY hasAccessChanged FINAL)
  /** The folder on show is being listed. */
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)
  /**
   * Only the files whose name holds this (any case), or, when it has an
   * operator or names a tag of the files listed (TagScope), those meeting
   * all its terms by the name or their tags and none of its `-` tags;
   * folders all stay, so the search goes on inside them. A content:// tree
   * has no tags: its files go by the name.
   */
  Q_PROPERTY(
      QString search READ search WRITE setSearch NOTIFY searchChanged FINAL)
  /**
   * The paths of the files listed (the folders opened inside included),
   * read while there is a search: the bar's tag suggestions count among
   * them.
   */
  Q_PROPERTY(
      QStringList scopePaths READ scopePaths NOTIFY scopePathsChanged FINAL)
  /**
   * Whether hidden files and folders (".name", what "Hide" makes) show;
   * kept for the next run.
   */
  Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY
                 showHiddenChanged FINAL)

 public:
  enum Role {
    kNameRole = Qt::UserRole + 100,
    kUrlRole,
    kKindRole, /**< ItemKind::Folder, Video, Audio, Image. */
    kIsFolderRole,
    kDepthRole, /**< 0 for the folder on show, 1 inside one opened in it... */
    kExpandedRole, /**< A folder opened in place. */
    /** A folder's media files, worded ("3 files"); empty while unknown. */
    kCountRole,
    /** image://thumb/… (ThumbService), loaded only by the frames on screen. */
    kThumbnailRole,
    kAspectRole, /**< Width / height (ThumbService's page table); 0 unknown. */
    kExtRole,    /**< "mp4"...; empty for a folder. */
    kDurationRole, /**< In ms; -1 while unknown. */
  };

  /**
   * Not kByName: QML only reaches enum values that start with a capital.
   * Scrambled: a random order, new at each call (the user's "Scramble").
   */
  enum SortKey { ByName, ByDate, BySize, ByType, Scrambled };
  Q_ENUM(SortKey)

  explicit FileBrowser(QObject* parent = nullptr);
  ~FileBrowser() override;

  /**
   * The phone's shared storage (/storage/emulated/0); elsewhere the folder
   * that holds the Movies one, or the home folder.
   */
  static QString storagePath();
  /**
   * Whether url is a folder: a local one, or a content:// tree's (asked of
   * its provider).
   */
  static bool isFolder(const QUrl& url);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  QString folderName() const;
  QUrl folderUrl() const { return folder_; }
  bool canGoUp() const;
  QList<BrowserPlace> places() const { return places_; }
  int place() const;
  bool hasAccess() const { return folder_access_; }
  bool needsRestart() const { return needs_restart_; }
  bool driveRefused() const { return drive_refused_; }
  bool busy() const { return busy_; }
  QString search() const { return search_; }
  void setSearch(const QString& search);
  QStringList scopePaths() const { return scope_.paths(); }
  bool showHidden() const { return show_hidden_; }
  void setShowHidden(bool show);

  /**
   * Shows folder's contents (a file URL or a content:// tree document); it is
   * remembered for the next run.
   */
  Q_INVOKABLE void openFolderUrl(const QUrl& folder);
  /**
   * The cards and drives plugged in now, places from here on. The folder on
   * show goes back to the storage when its drive went.
   */
  void setVolumes(const QList<volumes::Volume>& volumes);
  /** A place's folder; Termux's asks Android's picker for it the first time. */
  Q_INVOKABLE void openPlace(int index);
  Q_INVOKABLE void goUp();
  /** Opens or closes the folder at row in place. */
  Q_INVOKABLE void toggle(int row);
  /**
   * Lists the folder on show and those opened in it again (the drawer
   * opening).
   */
  Q_INVOKABLE void refresh();
  /**
   * The gallery's permissions when missing, else "All files access", the one
   * a card or a drive takes.
   */
  Q_INVOKABLE void requestAccess();
  /** Ends the app, all saved, and starts it again (needsRestart). */
  Q_INVOKABLE void restartApp();
  /**
   * "All files access" (MANAGE_EXTERNAL_STORAGE), and its switch in Settings.
   */
  static bool hasAllFilesAccess();
  static void openAllFilesAccess();
  /**
   * Folders first, then files by name, date (modified), size or type, or
   * scrambled; kept for the next run. The enum named with its class: QML's
   * compiler resolves the signature as written.
   */
  Q_INVOKABLE void sortBy(owl::storage::FileBrowser::SortKey key,
                          bool ascending);
  /**
   * A file or folder was renamed or deleted (FileActions): if it is the
   * folder on show or one it is in, the browser follows it, or goes up to
   * the nearest folder left; the listings are made again.
   */
  Q_INVOKABLE void pathMoved(const QUrl& from, const QUrl& to);
  Q_INVOKABLE void pathRemoved(const QUrl& url);
  /**
   * The row at the top of the list when the user stopped scrolling it: kept
   * for the folder on show (ViewTops, saved), to open it there again.
   */
  Q_INVOKABLE void keepTop(int row);
  /**
   * The row kept for the folder on show, once its listing holds it; -1
   * otherwise.
   */
  Q_INVOKABLE int keptTop() const;
  /**
   * The files of the flat list, in its order, folders left out: while there
   * is a search, its results, to play through or keep as a playlist (the
   * user, 2026-12-18).
   */
  Q_INVOKABLE QList<QUrl> shownFiles() const;

  /** A file or folder of a listing. */
  struct Node {
    QString name;
    QUrl url;
    bool folder = false;
    owl::media::formats::MediaKind kind = owl::media::formats::MediaKind::kNone;
    qint64 size = -1;
    qint64 modified = -1; /**< ms since the epoch. */
    int count = -1;       /**< A folder's media files; -1 unknown. */
    /** Filled in the flat list. */
    int depth = 0;
    bool expanded = false;
  };

 signals:
  void folderChanged();
  void placesChanged();
  void placeChanged();
  void hasAccessChanged();
  void busyChanged();
  void searchChanged();
  void scopePathsChanged();
  void showHiddenChanged();

 private:
  /** Lists folder on a worker thread; listed() takes the result. */
  void list(const QUrl& folder);
  void listed(const QUrl& folder, bool ok, const QList<Node>& nodes,
              quint64 generation);
  /**
   * The flat list again from the listings, applied as the fewest row
   * changes, so the view keeps its place.
   */
  void rebuild();
  void flatten(const QUrl& folder, int depth, QList<Node>& rows) const;
  bool shows(const Node& node) const;
  /** The files listed, as the search's scope, while there is a search. */
  void updateScope();
  bool before(const Node& a, const Node& b) const;
  void setFolder(const QUrl& folder);
  void setBusy(bool busy);
  void watch();
  void checkAccess();
  /**
   * folder_access_, needs_restart_ and drive_refused_ again; whether any
   * changed.
   */
  bool updateAccess();
  /** The card or drive path is on; null on the phone's own storage. */
  const volumes::Volume* volumeOf(const QString& path) const;
  /** places(), with the volumes of now. */
  QList<BrowserPlace> placesNow() const;
  /** Asks Android for the volumes, off the GUI thread. */
  void readVolumes();
  /** Back from the picker: Termux's tree, if it was granted. */
  void checkTermux();
  /** ThumbService learnt the shapes or lengths of sources. */
  void factsChanged(const QList<QUrl>& sources);
  static owl::media::thumbs::ThumbService::Facts factsOf(const QUrl& url);

  QString storage_; /**< The phone's shared storage, or the home folder. */
  QUrl folder_;
  QList<volumes::Volume> volumes_;
  QList<BrowserPlace> places_;
  bool has_access_ = false;    /**< To the phone's own storage. */
  bool folder_access_ = false; /**< hasAccess(). */
  bool needs_restart_ = false;
  bool drive_refused_ = false;
  bool busy_ = false;
  bool termux_asked_ = false; /**< The picker is up for Termux's home. */
  QString search_;
  owl::library::search::SearchQuery query_; /**< search_, read. */
  owl::library::search::TagScope scope_;    /**< The listed files' tags. */
  bool by_tags_ = false; /**< scope_.wants(query_): what shows() asks. */
  bool show_hidden_ = false;
  SortKey sort_ = ByName;
  bool ascending_ = true;
  size_t scramble_seed_ = 0;
  QSettings settings_;
  ViewTops tops_;

  QHash<QUrl, QList<Node>> listings_; /**< By folder. */
  QSet<QUrl> expanded_;
  QList<Node> rows_;
  quint64 generation_ =
      0;               /**< A listing for an older folder on show is late. */
  QSet<QUrl> listing_; /**< Folders being listed. */
  QThreadPool pool_;
  QFileSystemWatcher watcher_;
  QSet<QUrl>
      changed_; /**< Folders the watcher saw change, listed in a moment. */
  QTimer changed_timer_;
};

}  // namespace owl::storage

#endif  // FILEBROWSER_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef FILEACTIONS_H
#define FILEACTIONS_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QUrl>

#include "downloadmanager.h"
#include "inforows.h"
#include "medialist.h"
#include "playersession.h"

namespace owl::storage {

/**
 * An entry of the item menu, as QML reads it (fileAction): key names what
 * FileActions::run() does; text is worded; icon names one of the menu's SVGs,
 * or is empty. ask says what the menu does before run(): "" nothing, "confirm"
 * a yes/no on question (red when danger), "name" a new name, "info" shows
 * FileActions::info().
 */
struct FileAction {
  Q_GADGET
  QML_VALUE_TYPE(fileAction)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString key MEMBER key FINAL)
  Q_PROPERTY(QString text MEMBER text FINAL)
  Q_PROPERTY(QString icon MEMBER icon FINAL)
  Q_PROPERTY(QString ask MEMBER ask FINAL)
  Q_PROPERTY(QString question MEMBER question FINAL)
  Q_PROPERTY(bool danger MEMBER danger FINAL)

 public:
  QString key;
  QString text;
  QString icon;
  QString ask;
  QString question;
  bool danger = false;

  friend bool operator==(const FileAction&, const FileAction&) = default;
};

/**
 * What a held item offers, for the item menu (ItemActions.qml) of the file
 * browser and of the playlist, and doing it. For a file or folder: play next,
 * add to the end, cut, copy, paste here (also to and from Termux's home, a
 * content:// tree, file by file), info, rename, open in the phone's
 * Files app, hide or show again, move to the trash, delete for good. For a
 * playlist entry also: move to the top or the end, remove from the playlist;
 * a link only gets those, download and info. The playlist and the saved
 * positions follow a rename, a move or a delete (PlayerSession). Copies run on
 * a worker thread: a video can take a minute.
 */
class FileActions : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(owl::media::playback::PlayerSession* session READ session WRITE
                 setSession NOTIFY sessionChanged FINAL)
  /** For "Download" on a link. */
  Q_PROPERTY(owl::jobs::DownloadManager* downloads READ downloads WRITE
                 setDownloads NOTIFY downloadsChanged FINAL)
  /** Something was copied or cut, to paste; and what, for the user. */
  Q_PROPERTY(bool canPaste READ canPaste NOTIFY clipboardChanged FINAL)
  Q_PROPERTY(
      QString clipboardText READ clipboardText NOTIFY clipboardChanged FINAL)
  /** A paste is copying. */
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)

 public:
  explicit FileActions(QObject* parent = nullptr);
  ~FileActions() override;

  owl::media::playback::PlayerSession* session() const { return session_; }
  void setSession(owl::media::playback::PlayerSession* session);
  owl::jobs::DownloadManager* downloads() const { return downloads_; }
  void setDownloads(owl::jobs::DownloadManager* downloads);
  bool canPaste() const { return !clipboard_.isEmpty(); }
  QString clipboardText() const;
  bool busy() const { return busy_; }

  /** What was copied or cut, into folder (a name taken gets " (2)"). */
  Q_INVOKABLE void paste(const QUrl& folder);

  /**
   * The menu for url, in order. list_row is the entry's row in list (the
   * drawer's, the one on show), or -1 for the file browser; no list means
   * the one that plays (the paused video's menu).
   */
  Q_INVOKABLE QList<owl::storage::FileAction> actionsFor(
      const QUrl& url, int list_row = -1,
      owl::library::MediaList* list = nullptr) const;
  /** The length the playlist knows for url, -1 if none (FileInfo's). */
  Q_INVOKABLE qint64 durationOf(const QUrl& url) const;
  /** The name rename starts from. */
  Q_INVOKABLE QString fileName(const QUrl& url) const;
  /**
   * Moves path to Android's trash if the app may do it by itself (no
   * dialog), elsewhere to the desktop's; true when the file is gone. For
   * ReduceManager's "replace the original".
   */
  static bool trashQuietly(const QString& path);

  /**
   * Does an action of actionsFor(); name is rename's new name. Failures go
   * to failed().
   */
  Q_INVOKABLE void run(const QString& key, const QUrl& url, int list_row = -1,
                       const QString& name = QString(),
                       owl::library::MediaList* list = nullptr);

  /**
   * What the files ticked (Selection) can have done to all of them: add to
   * the playlist, to one asked for, copy, cut, hide, the trash and delete.
   * The ones with an icon are the bar's buttons (SelectionBar.qml), the rest
   * its menu's.
   */
  Q_INVOKABLE QList<owl::storage::FileAction> actionsForMany(
      const QList<QUrl>& sources) const;
  /**
   * Does an action of actionsForMany() to all of sources: off the GUI
   * thread, one question of Android's for them all, and one word for those
   * that failed. removed() and moved() come for each.
   */
  Q_INVOKABLE void runMany(const QString& key, const QList<QUrl>& sources);

 signals:
  void sessionChanged();
  void downloadsChanged();
  void clipboardChanged();
  void busyChanged();
  void failed(const QString& message);
  /** "Reduce to 1080p": Main.qml asks where the copy goes (ReduceManager). */
  void reduceRequested(const QUrl& url);
  /** "Add to a playlist…": Main.qml asks which (PlaylistsDialog). */
  void addToRequested(const QUrl& url);
  /** The same, for all of these. */
  void addManyToRequested(const QList<QUrl>& sources);
  /**
   * Tags tapped in the info window of a held item (InfoWindow.qml): their
   * search, by text, on the home screen.
   */
  void tagSearchRequested(const QString& text);
  /** A file or folder was renamed (or hidden), or is gone: for the browser. */
  void moved(const QUrl& from, const QUrl& to);
  void removed(const QUrl& url);
  /**
   * Something was pasted into folder: for the browser to list it again (a
   * tree's folder isn't watched).
   */
  void pasted(const QUrl& folder);

 private:
  void pasteAcross(const QList<QUrl>& sources, const QUrl& folder);
  void listAction(const QString& key, const QUrl& url, int row,
                  owl::library::MediaList* list);
  /** list, or the one that plays. */
  owl::library::MediaList* listOr(owl::library::MediaList* list) const;
  void rename(const QUrl& url, const QString& name);
  void trash(const QUrl& url) { trashMany({url}); }
  /** On the worker: each by itself, then Android asks for the rest at once. */
  void trashMany(const QList<QUrl>& sources);
  /** Android's own question, for the paths it wouldn't trash without one. */
  void askToTrash(const QStringList& paths);
  void hideMany(const QList<QUrl>& sources);
  /** "“a.mp4”", or "3 files". */
  static QString named(const QStringList& names);
  void deleteForGood(const QUrl& url) { deleteMany({url}); }
  void deleteMany(const QList<QUrl>& sources);
  void openInFiles(const QUrl& url);
  void gone(const QUrl& url);
  /**
   * Back on screen: the files Android's trash dialog was asked for, gone if
   * the user said yes.
   */
  void checkPendingTrash();

  /** A paste or a delete starts or ends: busy while any runs. */
  void jobStarted();
  void jobEnded();
  void setBusy(bool busy);

  owl::media::playback::PlayerSession* session_ = nullptr;
  owl::jobs::DownloadManager* downloads_ = nullptr;
  QStringList pending_trash_; /**< Paths. */
  QList<QUrl> clipboard_;
  bool cut_ = false; /**< A paste moves what clipboard_ holds. */
  bool busy_ = false;
  int jobs_ = 0;           /**< Pastes and deletes queued or under way. */
  QSet<QString> deleting_; /**< Paths being deleted, not asked twice. */
  QThreadPool pool_;       /**< Copies and deletes, one at a time. */
};

}  // namespace owl::storage

#endif  // FILEACTIONS_H

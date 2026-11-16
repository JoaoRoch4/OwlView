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

// An entry of the item menu, as QML reads it (fileAction): key names what
// FileActions::run() does; text is worded; icon names one of the menu's SVGs,
// or is empty. ask says what the menu does before run(): "" nothing, "confirm"
// a yes/no on question (red when danger), "name" a new name, "info" shows
// FileActions::info().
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

// What a held item offers, for the item menu (ItemActions.qml) of the file
// browser and of the playlist, and doing it. For a file or folder: play next,
// add to the end, cut, copy, paste here (also to and from Termux's home, a
// content:// tree, file by file), info, rename, open in the phone's
// Files app, hide or show again, move to the trash, delete for good. For a
// playlist entry also: move to the top or the end, remove from the playlist;
// a link only gets those, download and info. The playlist and the saved
// positions follow a rename, a move or a delete (PlayerSession). Copies run on
// a worker thread: a video can take a minute.
class FileActions : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(PlayerSession* session READ session WRITE setSession NOTIFY
                 sessionChanged FINAL)
  // For "Download" on a link.
  Q_PROPERTY(DownloadManager* downloads READ downloads WRITE setDownloads NOTIFY
                 downloadsChanged FINAL)
  // Something was copied or cut, to paste; and what, for the user.
  Q_PROPERTY(bool canPaste READ canPaste NOTIFY clipboardChanged FINAL)
  Q_PROPERTY(
      QString clipboardText READ clipboardText NOTIFY clipboardChanged FINAL)
  // A paste is copying.
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)

 public:
  explicit FileActions(QObject* parent = nullptr);
  ~FileActions() override;

  PlayerSession* session() const { return session_; }
  void setSession(PlayerSession* session);
  DownloadManager* downloads() const { return downloads_; }
  void setDownloads(DownloadManager* downloads);
  bool canPaste() const { return !clipboard_.isEmpty(); }
  QString clipboardText() const;
  bool busy() const { return busy_; }

  // What was copied or cut, into folder (a name taken gets " (2)").
  Q_INVOKABLE void paste(const QUrl& folder);

  // The menu for url, in order. list_row is the entry's row in list (the
  // drawer's, the one on show), or -1 for the file browser; no list means
  // the one that plays (the paused video's menu).
  Q_INVOKABLE QList<FileAction> actionsFor(const QUrl& url, int list_row = -1,
                                           MediaList* list = nullptr) const;
  // What info shows, worded, read off the GUI thread (a folder's items
  // counted over FUSE, the file's type): infoReady() brings it.
  Q_INVOKABLE void requestInfo(const QUrl& url);
  // The name rename starts from.
  Q_INVOKABLE QString fileName(const QUrl& url) const;
  // Moves path to Android's trash if the app may do it by itself (no
  // dialog), elsewhere to the desktop's; true when the file is gone. For
  // ReduceManager's "replace the original".
  static bool trashQuietly(const QString& path);

  // Does an action of actionsFor(); name is rename's new name. Failures go
  // to failed().
  Q_INVOKABLE void run(const QString& key, const QUrl& url, int list_row = -1,
                       const QString& name = QString(),
                       MediaList* list = nullptr);

 signals:
  void sessionChanged();
  void downloadsChanged();
  void clipboardChanged();
  void busyChanged();
  void failed(const QString& message);
  // "Reduce to 1080p": Main.qml asks where the copy goes (ReduceManager).
  void reduceRequested(const QUrl& url);
  // "Add to a playlist…": Main.qml asks which (PlaylistsDialog).
  void addToRequested(const QUrl& url);
  // A file or folder was renamed (or hidden), or is gone: for the browser.
  void moved(const QUrl& from, const QUrl& to);
  void removed(const QUrl& url);
  // Something was pasted into folder: for the browser to list it again (a
  // tree's folder isn't watched).
  void pasted(const QUrl& folder);
  // requestInfo()'s answer.
  void infoReady(const QUrl& url, const QList<InfoRow>& rows);

 private:
  void pasteAcross(const QList<QUrl>& sources, const QUrl& folder);
  void listAction(const QString& key, const QUrl& url, int row,
                  MediaList* list);
  // list, or the one that plays.
  MediaList* listOr(MediaList* list) const;
  void rename(const QUrl& url, const QString& name);
  void trash(const QUrl& url);
  void deleteForGood(const QUrl& url);
  void openInFiles(const QUrl& url);
  void gone(const QUrl& url);
  // Back on screen: the files Android's trash dialog was asked for, gone if
  // the user said yes.
  void checkPendingTrash();

  // What info shows for url; duration_ms is its playlist entry's (-1 for
  // none). Touches nothing of this: it runs on info_pool_.
  static QList<InfoRow> infoOf(const QUrl& url, qint64 duration_ms);
  // A paste or a delete starts or ends: busy while any runs.
  void jobStarted();
  void jobEnded();
  void setBusy(bool busy);

  PlayerSession* session_ = nullptr;
  DownloadManager* downloads_ = nullptr;
  QStringList pending_trash_;  // Paths.
  QList<QUrl> clipboard_;
  bool cut_ = false;  // A paste moves what clipboard_ holds.
  bool busy_ = false;
  int jobs_ = 0;            // Pastes and deletes queued or under way.
  QSet<QString> deleting_;  // Paths being deleted, not asked twice.
  QThreadPool pool_;        // Copies and deletes, one at a time.
  QThreadPool info_pool_;   // Info, not behind a long copy.
};

#endif  // FILEACTIONS_H

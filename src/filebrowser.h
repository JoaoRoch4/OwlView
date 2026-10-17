// SPDX-License-Identifier: BSD-3-Clause

#ifndef FILEBROWSER_H
#define FILEBROWSER_H

#include <qqmlregistration.h>

#include <QByteArray>
#include <QFileSystemModel>
#include <QHash>
#include <QModelIndex>
#include <QPersistentModelIndex>
#include <QSet>
#include <QSettings>
#include <QString>
#include <QUrl>
#include <QVariant>
#include <QVariantList>

#include "thumbnailer.h"

// The phone's folders and the files the app opens (videos, audio, pictures),
// for the in-app file browser that replaces Android's pickers, slow to open.
// A QFileSystemModel, as in Qt's File System Explorer example
// (FileSystemModel), with one column and the folder shown as rootIndex.
// On Android it needs "All files access" (MANAGE_EXTERNAL_STORAGE): until then
// it lists nothing, and requestAccess() opens the switch in Settings.
class FileBrowser : public QFileSystemModel {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QModelIndex rootIndex READ rootIndex NOTIFY folderChanged)
  Q_PROPERTY(QString folderName READ folderName NOTIFY folderChanged)
  Q_PROPERTY(QUrl folderUrl READ folderUrl NOTIFY folderChanged)
  Q_PROPERTY(bool canGoUp READ canGoUp NOTIFY folderChanged)
  // [{name, path}]: the storage and its usual folders that exist; on a
  // desktop also the XDG user dirs and the mounted disks.
  Q_PROPERTY(QVariantList places READ places CONSTANT)
  Q_PROPERTY(bool hasAccess READ hasAccess NOTIFY hasAccessChanged)
  // Only the files whose name holds this (any case); folders all stay, so
  // the search goes on inside them.
  Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
  // Whether hidden files and folders (".name", what "Hide" makes) show;
  // kept for the next run.
  Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY
                 showHiddenChanged)

 public:
  enum Role {
    kKindRole = Qt::UserRole + 100,  // "folder", "video", "audio", "image".
    kUrlRole,
    // A file URL, or empty while there is none: made (Thumbnailer) once a
    // row asks for it, so only for the files on screen.
    kThumbnailRole,
  };

  // Not kByName: QML only reaches enum values that start with a capital.
  enum SortKey { ByName, ByDate, BySize, ByType };
  Q_ENUM(SortKey)

  explicit FileBrowser(QObject* parent = nullptr);

  // The phone's shared storage (/storage/emulated/0): Android's, or Termux's
  // (the folder that holds the Movies one); on a desktop the home folder.
  static QString storagePath();

  int columnCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  QModelIndex rootIndex() const { return root_index_; }
  QString folderName() const;
  QUrl folderUrl() const { return QUrl::fromLocalFile(folder_); }
  bool canGoUp() const;
  QVariantList places() const { return places_; }
  bool hasAccess() const { return has_access_; }
  QString search() const { return search_; }
  void setSearch(const QString& search);
  bool showHidden() const { return show_hidden_; }
  void setShowHidden(bool show);

  // Shows path's contents; it is remembered for the next run.
  Q_INVOKABLE void openFolder(const QString& path);
  Q_INVOKABLE void openFolderAt(const QModelIndex& index);
  Q_INVOKABLE void openFolderUrl(const QUrl& folder);
  Q_INVOKABLE void goUp();
  Q_INVOKABLE void requestAccess();
  // Folders first, then files by name, date (modified) or size; kept for the
  // next run.
  Q_INVOKABLE void sortBy(SortKey key, bool ascending);
  // A file or folder was renamed or deleted (FileActions): if it is the
  // folder on show or one it is in, the browser follows it, or goes up to
  // the nearest folder left.
  Q_INVOKABLE void pathMoved(const QUrl& from, const QUrl& to);
  Q_INVOKABLE void pathRemoved(const QUrl& url);

 signals:
  void folderChanged();
  void hasAccessChanged();
  void searchChanged();
  void showHiddenChanged();

 private:
  // Lists folder_ once there is access: before, a listing would be cached
  // empty.
  void showFolder();
  void checkAccess();
  // "Storage" on the phone, "Home" on a desktop.
  QString storageName() const;

  QString storage_;  // The phone's shared storage, or the home folder.
  QString folder_;
  QPersistentModelIndex root_index_;  // Rows above it may move.
  QVariantList places_;
  bool has_access_ = false;
  QString search_;
  bool show_hidden_ = false;
  QSettings settings_;
  mutable Thumbnailer thumbnailer_;
  mutable QSet<QUrl> asked_;  // Thumbnails requested.
};

#endif  // FILEBROWSER_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIADB_H
#define MEDIADB_H

#include <QList>
#include <QMutex>
#include <QString>
#include <QUrl>
#include <optional>

#include "entryorder.h"

struct sqlite3;

// The app's database (SQLite, vcpkg's, media.db in the app's data, the
// user's request of 2026-11-18): what the files say (size, date modified,
// folder), so the drawer's sort by date, size or folder reads none of them;
// MediaIndex writes what its walks find, from its thread (the only writer:
// main() makes the index after the database, so it is gone first). Room
// for the posts' tags, tied to a medium's id, not its path (media, tags,
// media_tags: the Image Board Helper's downloads, a later step). One
// connection behind a mutex, for any thread; nothing is written from the
// GUI's (src/CLAUDE.md).
class MediaDb {
 public:
  struct KeptFile {
    QString path;
    FileFacts facts;
  };

  // Opens path, made with its tables when new; isOpen() says whether it
  // worked (without it, nothing is kept and nothing found).
  explicit MediaDb(const QString& path);
  ~MediaDb();
  MediaDb(const MediaDb&) = delete;
  MediaDb& operator=(const MediaDb&) = delete;

  // The one made last (main()'s); null when none is alive.
  static MediaDb* instance();
  // media.db in the app's data (QStandardPaths::AppLocalDataLocation).
  static QString defaultPath();

  bool isOpen() const;
  // What was kept of the file at path; none if nothing was.
  std::optional<FileFacts> file(const QString& path) const;
  // What the database keeps of source (the walks' facts), else what the
  // file itself says (one stat): the sorts' facts, so a sort by date, size
  // or folder reads only the files no walk found (PlaylistSearch, and
  // PlaylistModel::sort, S6).
  static FileFacts factsOf(const QUrl& source);
  // Keeps these files' facts, in place of what was kept (one transaction).
  void putFiles(const QList<KeptFile>& files);

 private:
  sqlite3* db_ = nullptr;
  mutable QMutex mutex_;
};

#endif  // MEDIADB_H

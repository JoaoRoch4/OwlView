// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIADB_H
#define MEDIADB_H

#include <QList>
#include <QMutex>
#include <QString>
#include <QUrl>
#include <optional>

#include "entryorder.h"
#include "posttags.h"

struct sqlite3;

namespace owl::library::database {

/**
 * The app's database (SQLite, vcpkg's, media.db in the app's data, the
 * user's request of 2026-11-18): what the files say (size, date modified,
 * folder), so the drawer's sort by date, size or folder reads none of them;
 * MediaIndex writes what its walks find, from its thread (the only writer:
 * main() makes the index after the database, so it is gone first). Room
 * for the posts' tags, tied to a medium's id, not its path (media, tags,
 * media_tags: the Image Board Helper's downloads). Since schema 3, the
 * search's indexes: media's title and kind, each tag's count of uses and
 * FTS5 tables of the titles and the tags' names. One
 * connection behind a mutex, for any thread; nothing is written from the
 * GUI's (src/CLAUDE.md).
 */
class MediaDb {
 public:
  struct KeptFile {
    QString path;
    owl::library::FileFacts facts;
  };
  /**
   * A post an image board's download brought (schema 2, Hydrus-style): the
   * file's path now, the SHA-256 of the file as it came, and the post's
   * facts and tags.
   */
  struct KeptPost {
    QString path;
    QString sha256;
    owl::library::post::PostInfo info;
  };

  /**
   * Opens path, made with its tables when new; isOpen() says whether it
   * worked (without it, nothing is kept and nothing found).
   */
  explicit MediaDb(const QString& path);
  ~MediaDb();
  MediaDb(const MediaDb&) = delete;
  MediaDb& operator=(const MediaDb&) = delete;

  /** The one made last (main()'s); null when none is alive. */
  static MediaDb* instance();
  /** media.db in the app's data (QStandardPaths::AppLocalDataLocation). */
  static QString defaultPath();

  bool isOpen() const;
  /** What was kept of the file at path; none if nothing was. */
  std::optional<owl::library::FileFacts> file(const QString& path) const;
  /**
   * What the database keeps of source (the walks' facts), else what the
   * file itself says (one stat): the sorts' facts, so a sort by date, size
   * or folder reads only the files no walk found (PlaylistSearch, and
   * PlaylistModel::sort, S6).
   */
  static owl::library::FileFacts factsOf(const QUrl& source);
  /**
   * Keeps post (one transaction): its medium by the post's page (the same
   * post again replaces the first, tags included), its URLs and its tags.
   * Never from the GUI thread.
   */
  bool putPost(const KeptPost& post);
  /** The post kept for the page post, or for the file at path. */
  std::optional<KeptPost> postByUrl(const QUrl& post) const;
  std::optional<KeptPost> postOfFile(const QString& path) const;
  /** A kept medium's file moved from to to (the 1080p copy, a rename). */
  void movePath(const QString& from, const QString& to);
  /** Keeps these files' facts, in place of what was kept (one transaction). */
  void putFiles(const QList<KeptFile>& files);

 private:
  /** The post of the medium whose column is value (locks the mutex). */
  std::optional<KeptPost> postWhere(const char* column,
                                    const QString& value) const;

  sqlite3* db_ = nullptr;
  mutable QMutex mutex_;
};

}  // namespace owl::library::database

#endif  // MEDIADB_H

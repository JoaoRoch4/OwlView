// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIADB_H
#define MEDIADB_H

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QUrl>
#include <functional>
#include <optional>

#include "entryorder.h"
#include "posttags.h"
#include "searchquery.h"
#include "tagentry.h"

struct sqlite3;

#include "threadsafety.h"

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
  /**
   * A file a walk found. The title (the name the app shows) and the kind
   * (kindOf()) go to the file's medium for the search; empty, they come
   * from the path.
   */
  struct KeptFile {
    QString path;
    owl::library::FileFacts facts;
    QString title;
    QString kind;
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

  /** A medium a search found, with all its tags. */
  struct Candidate {
    qint64 id = 0;
    QString path;
    QString title;
    QString kind;
    qint64 modified = 0; /**< The file's, ms since 1970. */
    qint64 size = 0;
    QList<owl::library::post::PostTag> tags;
    bool byTitle = false; /**< A term met its title. */
    bool operator==(const Candidate&) const = default;
  };
  /** A tag the suggestions offer, with how many media have it. */
  using TagUse = TagEntry;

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
  /**
   * Starts over with an empty database (Settings' "Redo all", 2026-12-14):
   * closes this one, renames its file to `<path>.bak` (the backup before it
   * goes), and opens a new one with the current schema. The old one is
   * opened again if the rename fails (false). Never from the GUI thread.
   */
  bool reset();
  /**
   * Forgets what was read off the files (Settings' "Redo thumbnails", the
   * user, 2026-12-24: "refazer a metadata e o fichamento dos arquivos e a
   * estrutura de árvore e tudo"): every file and folder, and the media that
   * are only a file, with their tags. The posts downloaded stay, with their
   * tags; what is in their files is read again too. The next walks fill it
   * all anew. Never from the GUI thread.
   */
  bool forgetFiles();
  /**
   * The kind the search filters by, from a file's name: "video", "audio",
   * "gif", "image", or "" for none. ("animated", a WebP or APNG that moves,
   * needs the file's content: the import of the tags inside the files.)
   */
  static QString kindOf(const QString& file_name);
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
   * post again replaces the first, tags included), its URLs and its tags,
   * and the file's name and kind for the search. A medium a walk made for
   * the same file becomes the post's. Never from the GUI thread.
   */
  bool putPost(const KeptPost& post);
  /**
   * Keeps the tags read inside the file at path (one transaction), beside
   * those its post gave, none twice, and modified (the file's, ms since
   * 1970) as when they were read: tagsReadAt(). Never from the GUI thread.
   */
  bool putFileTags(const QString& path, qint64 modified,
                   const QList<owl::library::post::PostTag>& tags);
  /** The tags read inside a file, for putFileTags() of a batch. */
  struct FileTags {
    QString path;
    qint64 modified = 0; /**< The file's, ms since 1970. */
    QList<owl::library::post::PostTag> tags;
  };
  /**
   * putFileTags() of several files in one transaction (MediaIndex's
   * batches of the tags inside the files).
   */
  bool putFileTags(const QList<FileTags>& files);
  /** The file's modified when its tags were read last; none if never. */
  std::optional<qint64> tagsReadAt(const QString& path) const;

  /**
   * The media query may find (search's SearchScore decides which and in
   * what order): a term in the title (FTS5's trigram; LIKE for a term of
   * fewer than 3 letters, which the trigram doesn't index) or one of the
   * tags (by its whole name, or its start for a term with `*`), none with
   * an excluded tag, only those whose file a walk found, of kind ("" all;
   * "animated" takes video and gif too), the title's first, up to limit.
   * The text typed is always one FTS5 string, never its operators.
   */
  QList<Candidate> candidates(const owl::library::search::SearchQuery& query,
                              const QString& kind, int limit) const;
  /**
   * The paths of the media with a tag one of terms names (a search's `-`
   * terms): the Home leaves them out of what it finds by name, which the
   * database didn't filter.
   */
  QStringList pathsTagged(const QList<owl::library::search::Term>& terms) const;
  /**
   * Every tag some medium has (uses > 0), the most used first, then by
   * name; stamp, when given, gets tagStamp() of the same read.
   */
  QList<TagEntry> allTags(qint64* stamp = nullptr) const;
  /**
   * The tags' stamp: one more at each tag a medium gets or loses (schema
   * 4's triggers). The tags' cache keeps the one it was made from.
   */
  qint64 tagStamp() const;
  /**
   * Called after each write of tags (putPost(), putFileTags()), on the
   * thread that wrote, the lock held: the tags' cache asks to be made
   * again. Set once, before anything writes (main()).
   */
  void setTagsChanged(std::function<void()> changed);
  /** The tags whose name starts with prefix, the most used first. */
  QList<TagUse> suggestions(const QString& prefix, int limit) const;
  /** The tags of the media at paths (in batches), by path. */
  QHash<QString, QList<owl::library::post::PostTag>> tagsOf(
      const QStringList& paths) const;
  /** The post kept for the page post, or for the file at path. */
  std::optional<KeptPost> postByUrl(const QUrl& post) const;
  std::optional<KeptPost> postOfFile(const QString& path) const;
  /** The post kept whose file has the board's md5 (any case). */
  std::optional<KeptPost> postByMd5(const QString& md5) const;
  /**
   * The page of every post kept, as postByUrl() looks one up (fully
   * encoded), in one query: what the server's /v1/known checks a page of
   * posts against.
   */
  QSet<QString> postOrigins() const;
  /**
   * The board's md5 of every post's file kept (lowercase), in one query:
   * what /v1/known checks a file the script names by it against.
   */
  QSet<QString> postMd5s() const;
  /**
   * A kept medium's file moved from to to (the 1080p copy, a rename, a cut
   * and paste), or a folder, with what it holds: its media and its files'
   * facts follow it, so the search finds them where they are. Writes: never
   * from the GUI thread (moveLater()).
   */
  void movePath(const QString& from, const QString& to);
  /**
   * movePath() on the database's own thread, in the order asked: for the
   * GUI thread (MediaLists::relocateAll()).
   */
  void moveLater(const QString& from, const QString& to);
  /**
   * Keeps these files' facts, in place of what was kept, and each file's
   * medium with its title and kind (one transaction).
   */
  void putFiles(const QList<KeptFile>& files);

 private:
  /** The post of the medium whose column is value (locks the mutex). */
  std::optional<KeptPost> postWhere(const char* column,
                                    const QString& value) const;

  QString path_; /**< The database's file, for reset(). */
  sqlite3* db_ = nullptr;
  mutable owl::core::Mutex mutex_{"the database"};
  QThreadPool writer_; /**< moveLater()'s one thread. */
  std::function<void()> tags_changed_;
};

}  // namespace owl::library::database

#endif  // MEDIADB_H

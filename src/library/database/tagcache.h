// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGCACHE_H
#define TAGCACHE_H

#include <QString>
#include <QThreadPool>
#include <atomic>
#include <chrono>
#include <optional>

#include "tagentry.h"

namespace owl::library::database {

class MediaDb;

/**
 * The tags' cache, `tags.json` in the app's cache (the user, 2026-12-09:
 * "o DB ele acaba sempre alimentando o JSON, que vai ser a fonte mais
 * rápida de consulta"): every tag with its uses, what the tags window reads
 * first. The database stays the truth: after each write of tags it asks
 * for refresh(), and the file is made again from MediaDb::allTags() on a
 * thread of its own, a few writes in a row together in one. The file keeps
 * the database's stamp (MediaDb::tagStamp()), so a reader knows whether it
 * is late. Never on the GUI thread.
 */
class TagCache {
 public:
  /** db: the database it is made from; path: the file (tests: another). */
  explicit TagCache(MediaDb* db, QString path = defaultPath());
  /** Writes what is waiting at once, and waits for it. */
  ~TagCache();
  TagCache(const TagCache&) = delete;
  TagCache& operator=(const TagCache&) = delete;

  /** The one made last (main()'s); null when none is alive. */
  static TagCache* instance();
  /** `tags.json` in QStandardPaths::CacheLocation. */
  static QString defaultPath();

  const QString& path() const { return path_; }
  /** How long a refresh waits for the next writes (2 s; tests: 0). */
  void setDelay(std::chrono::milliseconds delay);

  /** The tags changed: the file made again after the delay. Any thread. */
  void refresh();
  /** The file made again only if its stamp isn't the database's. */
  void refreshIfStale();
  /** Waits for the refreshes asked so far (tests). */
  void wait();
  /** How many times the file was written (tests). */
  int writes() const { return writes_.load(); }

  /**
   * What the file at path holds; none when it is missing, unreadable or of
   * another format version. Any thread but the GUI's.
   */
  static std::optional<TagCacheFile> read(const QString& path);
  /** file into path (QSaveFile). Any thread but the GUI's. */
  static bool write(const QString& path, const TagCacheFile& file);

 private:
  /** The file from the database, now (on pool_). */
  void rebuild();

  MediaDb* const db_;
  const QString path_;
  QThreadPool pool_;
  std::atomic_bool pending_{false};
  std::atomic_bool stopping_{false};
  std::atomic<std::chrono::milliseconds::rep> delay_ms_{2000};
  std::atomic_int writes_{0};
};

}  // namespace owl::library::database

#endif  // TAGCACHE_H

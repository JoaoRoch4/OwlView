// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGENTRY_H
#define TAGENTRY_H

#include <QString>
#include <QtTypes>
#include <vector>

#include "qtreflect.h"

namespace owl::library::database {

/**
 * A tag of the library with how many media have it: a row of the tags
 * table (MediaDb::allTags(), the suggestions), a record of the tags' cache
 * (tags.bin) and a tag the tags window lists. One struct the whole way:
 * reflect-cpp reads it from a query's row (sqlrow.h) and from the cache in
 * MessagePack.
 */
struct TagEntry {
  QString name;
  QString ns; /**< "" for a general tag. */
  int uses = 0;
  bool operator==(const TagEntry&) const = default;
};

/** The tags' cache's format; a file of another is made again. */
inline constexpr int kTagCacheVersion = 1;

/** The tags' cache file (TagCache, tags.bin), whole. */
struct TagCacheFile {
  int version = kTagCacheVersion;
  /** MediaDb::tagStamp() when it was made: the database it came from. */
  qint64 stamp = 0;
  /** The tags with uses, the most used first, then by name. */
  std::vector<TagEntry> tags;
  bool operator==(const TagCacheFile&) const = default;
};

}  // namespace owl::library::database

#endif  // TAGENTRY_H

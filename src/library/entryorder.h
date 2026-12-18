// SPDX-License-Identifier: BSD-3-Clause

#ifndef ENTRYORDER_H
#define ENTRYORDER_H

#include <QString>
#include <QUrl>
#include <QtTypes>

#include "mediakind.h"
#include "medialist.h"

namespace owl::library {

/**
 * The drawer's sort, shared: what an entry is compared on, and how two
 * compare. PlaylistModel::sort reorders a playlist with it once; a fixed
 * list (History, Online, Device) keeps the order chosen in PlaylistSearch.
 */
struct OrderFacts {
  QString name; /**< A link's title stands for its name. */
  qint64 duration_ms = -1;
  /** What the file says, read only for the keys that need it (stat()). */
  qint64 size = -1;
  qint64 modified = -1; /**< Ms since 1970. */
  QString folder;       /**< Empty for a link. */
  int type = 4;         /**< Video, audio, picture, link, other. */
  /**
   * ByRandom: the entry's draw, a hash of its source with the list's seed:
   * the same seed gives the same order, as entries come and go.
   */
  quint32 draw = 0;
};

/**
 * What a file says, for ByDate, BySize and ByFolder: one stat() each, so a
 * list's order reads each of its files once (PlaylistSearch keeps them).
 */
struct FileFacts {
  qint64 size = -1;
  qint64 modified = -1; /**< Ms since 1970. */
  QString folder;
};
FileFacts fileFacts(const QUrl& source);
/** Whether key compares what the files say. */
bool needsFile(MediaList::SortKey key);

/**
 * An entry's facts for key: the file is read only for ByDate, BySize and
 * ByFolder.
 */
OrderFacts orderFacts(const QUrl& source, const QString& name,
                      qint64 duration_ms, owl::media::formats::MediaKind kind,
                      MediaList::SortKey key);

/**
 * Whether a comes before b in key's order: names in natural order ("ep2"
 * before "ep10"), unknown values last either way, links last by folder;
 * equal ones by name.
 */
bool comesBefore(const OrderFacts& a, const OrderFacts& b,
                 MediaList::SortKey key, bool ascending);

}  // namespace owl::library

#endif  // ENTRYORDER_H

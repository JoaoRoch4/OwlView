// SPDX-License-Identifier: BSD-3-Clause

#ifndef M3UFILE_H
#define M3UFILE_H

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUrl>

/**
 * @file
 * A playlist as an .m3u8 file, written and read (export and import): pure
 * functions, no files and no Qt Quick, so the caller decides where the bytes
 * come from and go (Android's document pickers, off the GUI thread).
 */
namespace owl::library::playlist::m3u {

struct Item {
  QUrl location;
  QString title; /**< Empty: the file's name is written in its place. */
  qint64 duration_ms = -1;
};

struct Playlist {
  QString name;
  QList<Item> items;
};

enum class ParseError {
  kNone,
  kEmpty,  /**< No entry to import. */
  kStream, /**< An HLS stream, not a playlist. Its tags are `#EXT-X-…`. */
};

struct Parsed {
  Playlist playlist;
  ParseError error = ParseError::kNone;
};

/**
 * The playlist as an extended M3U file. That is `#EXTM3U`,
 * `#PLAYLIST:<name>`, then per item `#EXTINF:<seconds or -1>,<title>` and
 * its location: a local file's path, any other URL fully encoded. UTF-8, no
 * BOM, "\n" line ends.
 */
QByteArray write(const Playlist& playlist);

/**
 * The playlist in bytes, read from base (the file's own URL: relative
 * locations are resolved against its folder when it is a local file, and
 * dropped under a content:// one, which has no folder to resolve against).
 * A BOM, "\r", blank lines and unknown comments are skipped; the name is
 * `#PLAYLIST:`'s, else base's file name without its extension.
 */
Parsed parse(const QByteArray& bytes, const QUrl& base);

}  // namespace owl::library::playlist::m3u

#endif  // M3UFILE_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef THUMBPAGES_H
#define THUMBPAGES_H

#include <QByteArray>
#include <QDateTime>
#include <QString>

/**
 * @file
 * The thumbnails' pages on disk (ThumbService): each source's picture at a
 * level, in dir, as plain BMP or compressed WebP (Settings' "Compress
 * thumbnails"). The two are kept side by side (AutorTodo, 2026-11-28: "as
 * thumbs comprimidas e raw devem ser preservadas, não uma substituir a
 * outra"): making one never removes the other, and switching the option
 * reads the format it asks for first, the other's while it lacks one.
 */
namespace owl::media::thumbs::thumbpages {

/** The page of key at level in dir. That is `<key>-<level>.webp` or `.bmp`. */
QString path(const QString& dir, const QString& key, int level, bool webp);
/**
 * The page there in the format asked for first, else in the other; empty
 * when there is none.
 */
QString find(const QString& dir, const QString& key, int level,
             bool prefer_webp);
/**
 * bytes as the page at path, through a .part file so a write cut short
 * never leaves half a page; the page in the other format stays.
 */
bool write(const QString& path, const QByteArray& bytes);

/**
 * Removes the pages (`.bmp`, `.webp`) and cut writes (`.part`) in dir last
 * changed before cutoff, and returns how many went. A page made after it,
 * and any other file, stays. Disk work: never on the GUI thread.
 */
int removeBefore(const QString& dir, const QDateTime& cutoff);

}  // namespace owl::media::thumbs::thumbpages

#endif  // THUMBPAGES_H

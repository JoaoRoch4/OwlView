// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGFILE_H
#define TAGFILE_H

#include <QByteArray>
#include <QString>
#include <optional>

#include "posttags.h"

namespace owl::library::post {

/**
 * Where a file keeps a post's tags (the image boards' downloads, the user's
 * request of 2026-11-25: inside the file, the best way for each format).
 */
enum class TagFormat {
  kMp4,        /**< MP4, M4V, MOV: TagLib's MP4 items. */
  kMatroska,   /**< WebM, MKV: TagLib's Matroska SimpleTags. */
  kXmpInside,  /**< JPEG, PNG, WebP, TIFF: XMP, by Exiv2. */
  kGif,        /**< GIF: the XMP application extension the XMP spec defines. */
  kXmpSidecar, /**< AVIF, HEIF, JXL: an XMP sidecar. Named `<file>.xmp`. */
  kNone,
};
/** By the file's extension. */
TagFormat tagFormatOf(const QString& path);

/**
 * How writeTags() keeps a file safe (the user's request of 2026-11-25: no
 * whole copy of a big video). A file just downloaded is written in place:
 * if it goes wrong it can be downloaded again. One the user already had is
 * written through a copy beside it while that is cheap, kCopyUpTo bytes at
 * most, in place past that; either way read back after.
 */
enum class TagWrite { kInPlace, kSafe };
inline constexpr qint64 kCopyUpTo = 64LL * 1024 * 1024;
/** Whether writeTags() goes through a copy for a file of size bytes. */
bool writesThroughACopy(qint64 size, TagWrite how);

/**
 * Writes info's tags into the file at path, as how says; read back after,
 * and on a failure a copy is dropped and the file left as it was. False if
 * nothing was written. Never on the GUI thread.
 */
bool writeTags(const QString& path, const PostInfo& info,
               TagWrite how = TagWrite::kSafe);

/**
 * The copy writeTags() makes beside the file. Its name is
 * `<path>.tagging.<ext>`: TagLib knows a format by its extension.
 */
QString taggingCopyOf(const QString& path);

/**
 * info as an XMP packet (Exiv2): dc:subject (the tags as "ns:name"),
 * lr:hierarchicalSubject ("ns|name": digiKam and Lightroom show a tree),
 * dc:creator, dc:source (the post's page), and the app's own qtmp: fields.
 * What JPEG, PNG, WebP, TIFF, a GIF and a .xmp beside a file keep.
 */
QByteArray xmpPacket(const PostInfo& info);
std::optional<PostInfo> postInfoFromXmp(const QByteArray& packet);

/** The post's tags a file keeps; none if it keeps none. */
std::optional<PostInfo> readTags(const QString& path);

}  // namespace owl::library::post

#endif  // TAGFILE_H

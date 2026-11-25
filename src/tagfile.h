// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGFILE_H
#define TAGFILE_H

#include <QByteArray>
#include <QString>
#include <optional>

#include "posttags.h"

// Where a file keeps a post's tags (the image boards' downloads, the user's
// request of 2026-11-25: inside the file, the best way for each format).
enum class TagFormat {
  kMp4,         // MP4, M4V, MOV: TagLib's MP4 items.
  kMatroska,    // WebM, MKV: TagLib's Matroska SimpleTags.
  kXmpInside,   // JPEG, PNG, WebP, TIFF: XMP, by Exiv2.
  kGif,         // GIF: the XMP application extension the XMP spec defines.
  kXmpSidecar,  // AVIF, HEIF, JXL: a <file>.xmp beside it.
  kNone,
};
// By the file's extension.
TagFormat tagFormatOf(const QString& path);

// Writes info's tags into the file at path: into a copy beside it first
// (<path>.tagging), read back, and only then put in the file's place; on any
// failure the file stays as it was and the copy goes. False if nothing was
// written. Never on the GUI thread.
bool writeTags(const QString& path, const PostInfo& info);

// The copy writeTags() makes beside the file: <path>.tagging.<ext> (TagLib
// knows a format by its extension).
QString taggingCopyOf(const QString& path);

// info as an XMP packet (Exiv2): dc:subject (the tags as "ns:name"),
// lr:hierarchicalSubject ("ns|name": digiKam and Lightroom show a tree),
// dc:creator, dc:source (the post's page), and the app's own qtmp: fields.
// What JPEG, PNG, WebP, TIFF, a GIF and a .xmp beside a file keep.
QByteArray xmpPacket(const PostInfo& info);
std::optional<PostInfo> postInfoFromXmp(const QByteArray& packet);

// The post's tags a file keeps; none if it keeps none.
std::optional<PostInfo> readTags(const QString& path);

#endif  // TAGFILE_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIAKIND_H
#define MEDIAKIND_H

#include <QString>
#include <QStringList>

// What the app does with a file, by its MIME type: plays videos and audio
// (WebM's VP8, VP9 and AV1 too, which Qt's FFmpeg decodes through the phone's
// MediaCodec), shows pictures (every format Qt's image readers take: GIF,
// WebP and AVIF animated or not, SVG animated too, JPEG, PNG, BMP, TIFF…).
enum class MediaKind { kNone, kVideo, kAudio, kImage };

// By MIME type name, such as "video/mp4" or a provider's "image/webp".
MediaKind mediaKindOfType(const QString& mime_type);
// By file name, from its extension.
MediaKind mediaKindOf(const QString& file_name);
// Whether a picture of this name moves (GIF, WebP, AVIF), shown frame by
// frame.
bool isAnimatedImage(const QString& file_name);
// Whether it is drawn, not decoded (SVG): shown by QtQuick.VectorImage, which
// plays its animations.
bool isVectorImage(const QString& file_name);
// "*.mp4", "*.gif", ...: every extension of a kind other than kNone.
QStringList mediaNameFilters();

#endif  // MEDIAKIND_H

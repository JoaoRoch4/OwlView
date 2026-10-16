// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEDIAKIND_H
#define MEDIAKIND_H

#include <QString>
#include <QStringList>

// What the app does with a file, by its MIME type: plays videos and audio,
// shows pictures (GIF, JPEG, PNG and WebP, animated or not).
enum class MediaKind { kNone, kVideo, kAudio, kImage };

// By MIME type name, such as "video/mp4" or a provider's "image/webp".
MediaKind mediaKindOfType(const QString& mime_type);
// By file name, from its extension.
MediaKind mediaKindOf(const QString& file_name);
// Whether a picture of this name moves (GIF, WebP), shown frame by frame.
bool isAnimatedImage(const QString& file_name);
// "*.mp4", "*.gif", ...: every extension of a kind other than kNone.
QStringList mediaNameFilters();

#endif  // MEDIAKIND_H

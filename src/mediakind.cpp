// SPDX-License-Identifier: BSD-3-Clause

#include "mediakind.h"

#include <QMimeDatabase>
#include <QMimeType>
#include <QSet>
#include <QStringView>

namespace {

// The pictures shown, by MIME type.
// AVIF through the app's own image plugin (avifhandler.h).
// SVG through Qt Svg (thumbnails) and QtQuick.VectorImage (shown, animated).
constexpr QStringView kImageTypes[] = {
    u"image/gif",  u"image/jpeg",          u"image/png",    u"image/webp",
    u"image/avif", u"image/avif-sequence", u"image/svg+xml"};

}  // namespace

MediaKind mediaKindOfType(const QString& mime_type) {
  if (mime_type.startsWith(QLatin1String("video/"))) return MediaKind::kVideo;
  if (mime_type.startsWith(QLatin1String("audio/"))) return MediaKind::kAudio;
  for (const QStringView type : kImageTypes) {
    if (mime_type == type) return MediaKind::kImage;
  }
  return MediaKind::kNone;
}

MediaKind mediaKindOf(const QString& file_name) {
  static const QMimeDatabase mimes;
  return mediaKindOfType(
      mimes.mimeTypeForFile(file_name, QMimeDatabase::MatchExtension).name());
}

bool isAnimatedImage(const QString& file_name) {
  static const QMimeDatabase mimes;
  const QString type =
      mimes.mimeTypeForFile(file_name, QMimeDatabase::MatchExtension).name();
  // AVIF may be a sequence; AnimatedImage shows a still one as well.
  return type == QLatin1String("image/gif") ||
         type == QLatin1String("image/webp") ||
         type.startsWith(QLatin1String("image/avif"));
}

bool isVectorImage(const QString& file_name) {
  static const QMimeDatabase mimes;
  return mimes.mimeTypeForFile(file_name, QMimeDatabase::MatchExtension)
             .name() == QLatin1String("image/svg+xml");
}

QStringList mediaNameFilters() {
  static const QStringList filters = [] {
    QSet<QString> patterns;
    for (const QMimeType& type : QMimeDatabase().allMimeTypes()) {
      if (mediaKindOfType(type.name()) == MediaKind::kNone) continue;
      for (const QString& pattern : type.globPatterns()) {
        patterns.insert(pattern.toLower());
      }
    }
    QStringList list(patterns.cbegin(), patterns.cend());
    list.sort();
    return list;
  }();
  return filters;
}

// SPDX-License-Identifier: BSD-3-Clause

#include "mediakind.h"

#include <QMimeDatabase>
#include <QMimeType>
#include <QSet>
#include <QStringView>

namespace {

// The pictures shown, by MIME type.
constexpr QStringView kImageTypes[] = {u"image/gif", u"image/jpeg",
                                       u"image/png", u"image/webp"};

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
  return type == QLatin1String("image/gif") ||
         type == QLatin1String("image/webp");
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

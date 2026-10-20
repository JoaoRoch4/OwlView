// SPDX-License-Identifier: BSD-3-Clause

#include "mediakind.h"

#include <QByteArray>
#include <QImageReader>
#include <QMimeDatabase>
#include <QMimeType>
#include <QSet>

namespace {

// The pictures shown: every type Qt's image readers take (2026-10-20, the
// user's request: all the formats Qt brings), so a plugin in the APK counts
// by itself. Qt's own (BMP, PNG, JPEG, GIF, PBM/PGM/PPM, XBM/XPM), Qt Image
// Formats' (WebP, TIFF, TGA, ICO, ICNS, WBMP), Qt Svg's (SVG: thumbnails;
// shown by QtQuick.VectorImage, animated) and the app's own plugins (AVIF,
// JPEG XL, cameras' RAW, and on Android HEIC: avifhandler.h, jxlhandler.h,
// rawhandler.h, heifhandler.h). By the
// MIME database's names: a plugin may declare an alias (image/x-ms-bmp for
// image/bmp).
const QSet<QString>& imageTypes() {
  static const QSet<QString> types = [] {
    const QMimeDatabase mimes;
    QSet<QString> found;
    for (const QByteArray& name : QImageReader::supportedMimeTypes()) {
      const QMimeType type = mimes.mimeTypeForName(QString::fromLatin1(name));
      found.insert(type.isValid() ? type.name() : QString::fromLatin1(name));
    }
    return found;
  }();
  return types;
}

}  // namespace

MediaKind mediaKindOfType(const QString& mime_type) {
  if (mime_type.startsWith(QLatin1String("video/"))) return MediaKind::kVideo;
  if (mime_type.startsWith(QLatin1String("audio/"))) return MediaKind::kAudio;
  if (imageTypes().contains(mime_type)) return MediaKind::kImage;
  // A provider's alias (image/x-ms-bmp): by the database's name.
  static const QMimeDatabase mimes;
  const QMimeType type = mimes.mimeTypeForName(mime_type);
  if (type.isValid() && type.name() != mime_type &&
      imageTypes().contains(type.name())) {
    return MediaKind::kImage;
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
  // AVIF and JPEG XL may be sequences; PlayerSession sends a still one to
  // Image (QImageReader::supportsAnimation).
  return type == QLatin1String("image/gif") ||
         type == QLatin1String("image/webp") ||
         type == QLatin1String("image/jxl") ||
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

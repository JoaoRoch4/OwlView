// SPDX-License-Identifier: BSD-3-Clause

#include "mediakind.h"

#include <QByteArray>
#include <QHash>
#include <QImageReader>
#include <QMimeDatabase>
#include <QMimeType>
#include <QSet>
#include <QStringView>
#include <algorithm>
#include <array>

#include "threadsafety.h"

namespace owl::media::formats {

namespace {

/**
 * The pictures shown: every type Qt's image readers take (2026-10-20, the
 * user's request: all the formats Qt brings), so a plugin in the APK counts
 * by itself. Qt's own (BMP, PNG, JPEG, GIF, PBM/PGM/PPM, XBM/XPM), Qt Image
 * Formats' (WebP, TIFF, TGA, ICO, ICNS, WBMP), Qt Svg's (SVG: thumbnails;
 * shown by QtQuick.VectorImage, animated) and the app's own plugins (AVIF,
 * JPEG XL, cameras' RAW, and on Android HEIC: avifhandler.h, jxlhandler.h,
 * rawhandler.h, heifhandler.h). By the
 * MIME database's names: a plugin may declare an alias (image/x-ms-bmp for
 * image/bmp).
 */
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

/**
 * Audio the MIME database (freedesktop's, which Qt embeds) has no file
 * pattern for, though FFmpeg plays it: Dolby Digital Plus (.eac3, .ec3),
 * Dolby TrueHD (.thd, .mlp), True Audio (.tta) and DSD (.dsf, .dff).
 */
constexpr std::array<QLatin1StringView, 7> kUnlistedAudio{
    QLatin1StringView("eac3"), QLatin1StringView("ec3"),
    QLatin1StringView("thd"),  QLatin1StringView("mlp"),
    QLatin1StringView("tta"),  QLatin1StringView("dsf"),
    QLatin1StringView("dff")};

bool isUnlistedAudio(const QString& file_name) {
  const qsizetype dot = file_name.lastIndexOf(QLatin1Char('.'));
  if (dot < 0) return false;
  const QStringView extension = QStringView(file_name).mid(dot + 1);
  return std::ranges::any_of(kUnlistedAudio, [extension](QLatin1StringView e) {
    return extension.compare(e, Qt::CaseInsensitive) == 0;
  });
}

/** What a file name's type says of it. */
struct NameFacts {
  MediaKind kind = MediaKind::kNone;
  bool animated = false; /**< isAnimatedImage(). */
  bool vector = false;   /**< isVectorImage(). */
};

/** Longer than this is no extension (a URL's query), and isn't kept. */
constexpr qsizetype kLongestExtension = 12;

/** The facts by extension, asked from any thread. */
struct KnownNames {
  owl::core::Mutex mutex; /**< Guards what follows. */
  QHash<QString, NameFacts> by_extension OWL_GUARDED_BY(mutex);
};

KnownNames& knownNames() {
  static KnownNames kept;
  return kept;
}

/** The facts by the MIME database, which matches its glob patterns anew. */
NameFacts lookUp(const QString& file_name) {
  static const QMimeDatabase mimes;
  const QString type =
      mimes.mimeTypeForFile(file_name, QMimeDatabase::MatchExtension).name();
  NameFacts facts;
  facts.kind = mediaKindOfType(type);
  if (facts.kind == MediaKind::kNone && isUnlistedAudio(file_name)) {
    facts.kind = MediaKind::kAudio;
  }
  // AVIF and JPEG XL may be sequences; PlayerSession sends a still one to
  // Image (QImageReader::supportsAnimation).
  facts.animated = type == QLatin1String("image/gif") ||
                   type == QLatin1String("image/webp") ||
                   type == QLatin1String("image/jxl") ||
                   type.startsWith(QLatin1String("image/avif"));
  facts.vector = type == QLatin1String("image/svg+xml");
  return facts;
}

/**
 * The facts, kept by extension (2026-10-25, docs/otimizacoes-2026-10-25.md,
 * item 3): every listing, playlist entry and thumbnail asks, some under
 * ThumbService's mutex, and each tile again whenever its size changes. The
 * file's own extension: a dot in a folder's name is none. A name without one
 * goes to the database.
 */
NameFacts factsOf(const QString& file_name) {
  const QStringView name =
      QStringView(file_name).mid(file_name.lastIndexOf(QLatin1Char('/')) + 1);
  const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
  const QStringView extension = dot < 0 ? QStringView() : name.mid(dot + 1);
  if (extension.isEmpty() || extension.size() > kLongestExtension) {
    return lookUp(file_name);
  }
  const QString key = extension.toString().toLower();
  KnownNames& known = knownNames();
  {
    const owl::core::MutexLocker lock(&known.mutex);
    if (const auto it = known.by_extension.constFind(key);
        it != known.by_extension.cend()) {
      return *it;
    }
  }
  const NameFacts facts = lookUp(file_name);
  const owl::core::MutexLocker lock(&known.mutex);
  known.by_extension.insert(key, facts);
  return facts;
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
  return factsOf(file_name).kind;
}

bool isAnimatedImage(const QString& file_name) {
  return factsOf(file_name).animated;
}

bool isVectorImage(const QString& file_name) {
  return factsOf(file_name).vector;
}

void allowLargePictures() { QImageReader::setAllocationLimit(kPictureLimitMb); }

QStringList mediaNameFilters() {
  static const QStringList filters = [] {
    QSet<QString> patterns;
    for (const QMimeType& type : QMimeDatabase().allMimeTypes()) {
      if (mediaKindOfType(type.name()) == MediaKind::kNone) continue;
      for (const QString& pattern : type.globPatterns()) {
        patterns.insert(pattern.toLower());
      }
    }
    for (const QLatin1StringView extension : kUnlistedAudio) {
      patterns.insert(QStringLiteral("*.") + extension);
    }
    QStringList list(patterns.cbegin(), patterns.cend());
    list.sort();
    return list;
  }();
  return filters;
}

}  // namespace owl::media::formats

#include "moc_mediakind.cpp"  // IWYU pragma: keep

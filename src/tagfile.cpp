// SPDX-License-Identifier: BSD-3-Clause

#include "tagfile.h"

#include <taglib/fileref.h>
#include <taglib/tpropertymap.h>
#include <taglib/tstring.h>
#include <taglib/tstringlist.h>

#include <QFile>
#include <QFileInfo>
#include <QHash>

namespace {

// TagLib's text from a QString, and back (UTF-8 both ways).
TagLib::String toTag(const QString& text) {
  return {text.toStdString(), TagLib::String::UTF8};
}
QString fromTag(const TagLib::String& text) {
  return QString::fromStdString(text.to8Bit(true));
}
TagLib::StringList toTags(const QStringList& texts) {
  TagLib::StringList list;
  for (const QString& text : texts) list.append(toTag(text));
  return list;
}

// The app's own keys, beside the standard ones.
constexpr char kTags[] = "QTMP_TAGS";
constexpr char kPost[] = "QTMP_POST";
constexpr char kSource[] = "QTMP_SOURCE";
constexpr char kMd5[] = "QTMP_MD5";
constexpr char kSite[] = "QTMP_SITE";
constexpr char kId[] = "QTMP_ID";

QString first(const TagLib::PropertyMap& map, const char* key) {
  const auto it = map.find(key);
  return it == map.end() || it->second.isEmpty() ? QString()
                                                 : fromTag(it->second.front());
}

// Matroska's KEYWORDS: the tags separated by ", ", a comma inside a name
// written \, (and a backslash \\).
QString keywordsOf(const QList<PostTag>& tags) {
  QStringList parts;
  for (const PostTag& tag : tags) {
    QString text = tag.text();
    text.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    text.replace(QLatin1Char(','), QLatin1String("\\,"));
    parts.append(text);
  }
  return parts.join(QLatin1String(", "));
}
QStringList tagsOfKeywords(const QString& keywords) {
  QStringList tags;
  QString current;
  for (qsizetype i = 0; i < keywords.size(); ++i) {
    const QChar c = keywords.at(i);
    if (c == u'\\' && i + 1 < keywords.size()) {
      current.append(keywords.at(++i));
    } else if (c == u',') {
      tags.append(current.trimmed());
      current.clear();
    } else {
      current.append(c);
    }
  }
  if (!current.trimmed().isEmpty()) tags.append(current.trimmed());
  return tags;
}

TagLib::FileRef openFile(const QString& path) {
  return TagLib::FileRef(QFile::encodeName(path).constData(),
                         /*readAudioProperties=*/false);
}

// Writes info into the file at path, in place.
bool writeInPlace(const QString& path, const PostInfo& info, TagFormat format) {
  TagLib::FileRef ref = openFile(path);
  if (ref.isNull() || !ref.file()->isValid()) return false;
  TagLib::PropertyMap map = ref.file()->properties();
  QStringList texts;
  for (const PostTag& tag : info.tags) texts.append(tag.text());
  const QString post = info.post.toString(QUrl::FullyEncoded);
  map.replace("ARTIST", toTags(info.creators()));
  map.replace(format == TagFormat::kMatroska ? "URL" : "COMMENT",
              toTags({post}));
  if (format == TagFormat::kMatroska) {
    map.replace("KEYWORDS", toTags({keywordsOf(info.tags)}));
  }
  map.replace(kTags, toTags(texts));
  map.replace(kPost, toTags({post}));
  map.replace(kSource, toTags({info.source.toString(QUrl::FullyEncoded)}));
  map.replace(kMd5, toTags({info.md5}));
  map.replace(kSite, toTags({info.site}));
  map.replace(kId, toTags({info.id}));
  ref.file()->setProperties(map);
  return ref.save();
}

}  // namespace

QString taggingCopyOf(const QString& path) {
  return path + QStringLiteral(".tagging.") + QFileInfo(path).suffix();
}

QByteArray xmpPacket(const PostInfo&) { return {}; }

std::optional<PostInfo> postInfoFromXmp(const QByteArray&) {
  return std::nullopt;
}

TagFormat tagFormatOf(const QString& path) {
  static const QHash<QString, TagFormat> kFormats{
      {QStringLiteral("mp4"), TagFormat::kMp4},
      {QStringLiteral("m4v"), TagFormat::kMp4},
      {QStringLiteral("mov"), TagFormat::kMp4},
      {QStringLiteral("webm"), TagFormat::kMatroska},
      {QStringLiteral("mkv"), TagFormat::kMatroska},
      {QStringLiteral("jpg"), TagFormat::kXmpInside},
      {QStringLiteral("jpeg"), TagFormat::kXmpInside},
      {QStringLiteral("png"), TagFormat::kXmpInside},
      {QStringLiteral("webp"), TagFormat::kXmpInside},
      {QStringLiteral("tif"), TagFormat::kXmpInside},
      {QStringLiteral("tiff"), TagFormat::kXmpInside},
      {QStringLiteral("gif"), TagFormat::kGif},
      {QStringLiteral("avif"), TagFormat::kXmpSidecar},
      {QStringLiteral("heif"), TagFormat::kXmpSidecar},
      {QStringLiteral("heic"), TagFormat::kXmpSidecar},
      {QStringLiteral("jxl"), TagFormat::kXmpSidecar}};
  return kFormats.value(QFileInfo(path).suffix().toLower(), TagFormat::kNone);
}

bool writeTags(const QString& path, const PostInfo& info) {
  const TagFormat format = tagFormatOf(path);
  if (format != TagFormat::kMp4 && format != TagFormat::kMatroska) {
    return false;
  }
  // A copy first, read back, then in the file's place: the file is never
  // half written.
  // Named <file>.tagging.<ext>: TagLib knows a format by its extension.
  const QString copy = taggingCopyOf(path);
  QFile::remove(copy);
  if (!QFile::copy(path, copy)) return false;
  QFile(copy).setPermissions(QFile(path).permissions() | QFile::WriteOwner);
  const bool written = writeInPlace(copy, info, format);
  const std::optional<PostInfo> read = written ? readTags(copy) : std::nullopt;
  if (!read || read->post != info.post ||
      read->tags.size() != info.tags.size()) {
    QFile::remove(copy);
    return false;
  }
  if (!QFile::remove(path) || !QFile::rename(copy, path)) {
    QFile::remove(copy);
    return false;
  }
  return true;
}

std::optional<PostInfo> readTags(const QString& path) {
  const TagFormat format = tagFormatOf(path);
  if (format != TagFormat::kMp4 && format != TagFormat::kMatroska) {
    return std::nullopt;
  }
  TagLib::FileRef ref = openFile(path);
  if (ref.isNull() || !ref.file()->isValid()) return std::nullopt;
  const TagLib::PropertyMap map = ref.file()->properties();
  PostInfo info;
  info.post = QUrl(first(map, kPost));
  if (const auto tags = map.find(kTags); tags != map.end()) {
    for (const TagLib::String& text : tags->second) {
      info.tags.append(postTagFromText(fromTag(text)));
    }
  } else if (format == TagFormat::kMatroska) {
    for (const QString& text : tagsOfKeywords(first(map, "KEYWORDS"))) {
      info.tags.append(postTagFromText(text));
    }
  }
  if (info.post.isEmpty() && info.tags.isEmpty()) return std::nullopt;
  info.source = QUrl(first(map, kSource));
  info.md5 = first(map, kMd5);
  info.site = first(map, kSite);
  info.id = first(map, kId);
  return info;
}

// SPDX-License-Identifier: BSD-3-Clause

#include "tagfile.h"

#include <taglib/fileref.h>
#include <taglib/tpropertymap.h>
#include <taglib/tstring.h>
#include <taglib/tstringlist.h>

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <array>
#include <exiv2/exiv2.hpp>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>

#include "applogcalls.h"
#include "gifxmp.h"
#include "webaddresses.h"

namespace owl::library::post {

namespace {

/** TagLib's text from a QString, and back (UTF-8 both ways). */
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

/** The app's own keys, beside the standard ones. */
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

/**
 * Matroska's KEYWORDS: the tags separated by ", ", a comma inside a name
 * written \, (and a backslash \\).
 */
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

/** The app's own XMP namespace, for what dc: has no field for. */
constexpr char kQtmpUri[] = OWL_XMP_NAMESPACE;

void setUpExiv2() {
  static std::once_flag once;
  std::call_once(once, [] {
    Exiv2::XmpParser::initialize();
    Exiv2::XmpProperties::registerNs(kQtmpUri, "qtmp");
  });
}

std::string toStd(const QString& text) { return text.toStdString(); }

/** The keys this app writes, erased before writing again. */
constexpr std::array<const char*, 9> kXmpKeys{
    "Xmp.dc.subject", "Xmp.lr.hierarchicalSubject",
    "Xmp.dc.creator", "Xmp.dc.source",
    "Xmp.qtmp.post",  "Xmp.qtmp.source",
    "Xmp.qtmp.md5",   "Xmp.qtmp.site",
    "Xmp.qtmp.id"};

void putArray(Exiv2::XmpData& xmp, const char* key, Exiv2::TypeId type,
              const QStringList& items) {
  if (items.isEmpty()) return;
  Exiv2::Value::UniquePtr value = Exiv2::Value::create(type);
  for (const QString& item : items) value->read(toStd(item));
  xmp.add(Exiv2::XmpKey(key), value.get());
}

void putText(Exiv2::XmpData& xmp, const char* key, const QString& text) {
  if (!text.isEmpty()) xmp[key] = toStd(text);
}

/** info into xmp, in place of what this app wrote before. */
void fillXmp(Exiv2::XmpData& xmp, const PostInfo& info) {
  setUpExiv2();
  for (const char* key : kXmpKeys) {
    const auto it = xmp.findKey(Exiv2::XmpKey(key));
    if (it != xmp.end()) xmp.erase(it);
  }
  QStringList subjects;
  QStringList hierarchy;
  for (const PostTag& tag : info.tags) {
    subjects.append(tag.text());
    hierarchy.append(tag.ns.isEmpty() ? tag.name
                                      : tag.ns + QLatin1Char('|') + tag.name);
  }
  putArray(xmp, "Xmp.dc.subject", Exiv2::xmpBag, subjects);
  putArray(xmp, "Xmp.lr.hierarchicalSubject", Exiv2::xmpBag, hierarchy);
  putArray(xmp, "Xmp.dc.creator", Exiv2::xmpSeq, info.creators());
  const QString post = info.post.toString(QUrl::FullyEncoded);
  putText(xmp, "Xmp.dc.source", post);
  putText(xmp, "Xmp.qtmp.post", post);
  putText(xmp, "Xmp.qtmp.source", info.source.toString(QUrl::FullyEncoded));
  putText(xmp, "Xmp.qtmp.md5", info.md5);
  putText(xmp, "Xmp.qtmp.site", info.site);
  putText(xmp, "Xmp.qtmp.id", info.id);
}

QString xmpText(const Exiv2::XmpData& xmp, const char* key) {
  const auto it = xmp.findKey(Exiv2::XmpKey(key));
  return it == xmp.end() ? QString() : QString::fromStdString(it->toString());
}

std::optional<PostInfo> postInfoOfXmp(const Exiv2::XmpData& xmp) {
  PostInfo info;
  info.post = QUrl(xmpText(xmp, "Xmp.qtmp.post"));
  if (info.post.isEmpty()) info.post = QUrl(xmpText(xmp, "Xmp.dc.source"));
  if (const auto it = xmp.findKey(Exiv2::XmpKey("Xmp.dc.subject"));
      it != xmp.end()) {
    for (size_t i = 0; i < it->count(); ++i) {
      info.tags.append(
          postTagFromText(QString::fromStdString(it->toString(i))));
    }
  }
  if (info.post.isEmpty() && info.tags.isEmpty()) return std::nullopt;
  info.source = QUrl(xmpText(xmp, "Xmp.qtmp.source"));
  info.md5 = xmpText(xmp, "Xmp.qtmp.md5");
  info.site = xmpText(xmp, "Xmp.qtmp.site");
  info.id = xmpText(xmp, "Xmp.qtmp.id");
  return info;
}

/** info as XMP inside the picture at path (Exiv2), in place. */
bool writeXmpInPlace(const QString& path, const PostInfo& info) {
  setUpExiv2();
  try {
    Exiv2::Image::UniquePtr image = Exiv2::ImageFactory::open(toStd(path));
    image->readMetadata();
    fillXmp(image->xmpData(), info);
    image->writeMetadata();
    return true;
  } catch (const Exiv2::Error& error) {
    owl::core::applog::warning(owl::core::applog::kLibrary, "tags: {}: {}",
                               path, error.what());
    return false;
  }
}

std::optional<PostInfo> readXmpInside(const QString& path) {
  setUpExiv2();
  try {
    Exiv2::Image::UniquePtr image = Exiv2::ImageFactory::open(toStd(path));
    image->readMetadata();
    return postInfoOfXmp(image->xmpData());
  } catch (const Exiv2::Error&) {
    return std::nullopt;
  }
}

/** info as XMP in the GIF at path, in place. */
bool writeGifInPlace(const QString& path, const PostInfo& info) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return false;
  const QByteArray tagged = gifWithXmp(file.readAll(), xmpPacket(info));
  file.close();
  if (tagged.isEmpty()) return false;
  QSaveFile out(path);
  return out.open(QIODevice::WriteOnly) && out.write(tagged) == tagged.size() &&
         out.commit();
}

QString sidecarOf(const QString& path) { return path + QStringLiteral(".xmp"); }

TagLib::FileRef openFile(const QString& path) {
  return TagLib::FileRef(QFile::encodeName(path).constData(),
                         /*readAudioProperties=*/false);
}

/** Writes info into the file at path, in place. */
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

QByteArray xmpPacket(const PostInfo& info) {
  Exiv2::XmpData xmp;
  fillXmp(xmp, info);
  std::string packet;
  if (Exiv2::XmpParser::encode(packet, xmp) != 0) return {};
  return QByteArray::fromStdString(packet);
}

std::optional<PostInfo> postInfoFromXmp(const QByteArray& packet) {
  setUpExiv2();
  Exiv2::XmpData xmp;
  if (Exiv2::XmpParser::decode(xmp, packet.toStdString()) != 0) {
    return std::nullopt;
  }
  return postInfoOfXmp(xmp);
}

bool writesThroughACopy(qint64 size, TagWrite how) {
  return how == TagWrite::kSafe && size <= kCopyUpTo;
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
      {QStringLiteral("jxl"), TagFormat::kXmpSidecar},
      {QStringLiteral("bmp"), TagFormat::kXmpSidecar},
      {QStringLiteral("tga"), TagFormat::kXmpSidecar},
      {QStringLiteral("ico"), TagFormat::kXmpSidecar}};
  return kFormats.value(QFileInfo(path).suffix().toLower(), TagFormat::kNone);
}

namespace {

/** info into the file at path itself, by its format's own way. */
bool writeInto(const QString& path, const PostInfo& info, TagFormat format) {
  switch (format) {
    case TagFormat::kXmpInside:
      return writeXmpInPlace(path, info);
    case TagFormat::kGif:
      return writeGifInPlace(path, info);
    default:
      return writeInPlace(path, info, format);
  }
}

}  // namespace

bool writeTags(const QString& path, const PostInfo& info, TagWrite how) {
  const TagFormat format = tagFormatOf(path);
  if (format == TagFormat::kXmpSidecar) {
    // Nothing writes inside these: the packet beside the file.
    const QByteArray packet = xmpPacket(info);
    QSaveFile sidecar(sidecarOf(path));
    return !packet.isEmpty() && QFileInfo::exists(path) &&
           sidecar.open(QIODevice::WriteOnly) &&
           sidecar.write(packet) == packet.size() && sidecar.commit();
  }
  if (format == TagFormat::kNone) return false;
  // A big file, or one just downloaded: in place, read back after (no whole
  // copy of a video, the user's request of 2026-11-25).
  if (!writesThroughACopy(QFileInfo(path).size(), how)) {
    if (!writeInto(path, info, format)) return false;
    const std::optional<PostInfo> read = readTags(path);
    return read && read->post == info.post &&
           read->tags.size() == info.tags.size();
  }
  // A small file the user had: a copy first, read back, then in the file's
  // place, so it is never half written.
  // Named <file>.tagging.<ext>: TagLib knows a format by its extension.
  const QString copy = taggingCopyOf(path);
  QFile::remove(copy);
  if (!QFile::copy(path, copy)) return false;
  QFile(copy).setPermissions(QFile(path).permissions() | QFile::WriteOwner);
  const bool written = writeInto(copy, info, format);
  const std::optional<PostInfo> read = written ? readTags(copy) : std::nullopt;
  if (!read || read->post != info.post ||
      read->tags.size() != info.tags.size()) {
    QFile::remove(copy);
    return false;
  }
  // One step that replaces the original (rename(2) on POSIX, MoveFileEx with
  // REPLACE_EXISTING on Windows): the file is the old one or the new one,
  // never gone. QFile::rename won't overwrite, and a remove first would lose
  // the user's file if the rename then failed.
  std::error_code error;
  std::filesystem::rename(std::filesystem::path(copy.toStdU16String()),
                          std::filesystem::path(path.toStdU16String()), error);
  if (error) {
    QFile::remove(copy);  // The original is untouched.
    return false;
  }
  return true;
}

std::optional<PostInfo> readTags(const QString& path) {
  const TagFormat format = tagFormatOf(path);
  if (format == TagFormat::kXmpInside) return readXmpInside(path);
  if (format == TagFormat::kGif) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return std::nullopt;
    const std::optional<QByteArray> packet = gifXmp(file.readAll());
    return packet ? postInfoFromXmp(*packet) : std::nullopt;
  }
  if (format == TagFormat::kXmpSidecar) {
    QFile sidecar(sidecarOf(path));
    return sidecar.open(QIODevice::ReadOnly)
               ? postInfoFromXmp(sidecar.readAll())
               : std::nullopt;
  }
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

}  // namespace owl::library::post

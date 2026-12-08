// SPDX-License-Identifier: BSD-3-Clause

// stl::fileinfo::readTags(): what the OwlView's writeTags() wrote, read
// back from each format's own place, through the TagLib and Exiv2 wrappers
// (taglib/, exiv2/) and the GIF's extension (image/gifxmp.h). A tag is the
// user's text: unlike the info fields, nothing is trimmed nor dropped as an
// "unknown" word (a tag may be called none).

#include "stl/fileinfo/tags.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>

#include "image/gifxmp.h"
#include "stl/fileinfo/source.h"

#if OWL_STL_TAGLIB
#include "taglib/properties.h"
#endif
#if OWL_STL_EXIV2
#include "exiv2/xmp.h"
#endif

namespace stl::fileinfo {

namespace {

#if OWL_STL_TAGLIB
/** The OwlView's own TagLib keys, beside the standard ones (tagfile.cpp). */
constexpr std::string_view kTagsKey = "QTMP_TAGS";
constexpr std::string_view kPostKey = "QTMP_POST";
constexpr std::string_view kSourceKey = "QTMP_SOURCE";
constexpr std::string_view kMd5Key = "QTMP_MD5";
constexpr std::string_view kSiteKey = "QTMP_SITE";
constexpr std::string_view kIdKey = "QTMP_ID";
/** Matroska's own field for keywords, the tags without the app's key. */
constexpr std::string_view kKeywordsKey = "KEYWORDS";
#endif

/** An extension and the format that keeps tags in it. */
struct FormatOf {
  std::string_view extension;
  TagFormat format;
};
/** The app's tagFormatOf() table; tst_fileinfotags keeps the two equal. */
constexpr std::array<FormatOf, 19> kFormats{{
    {"mp4", TagFormat::kMp4},         {"m4v", TagFormat::kMp4},
    {"mov", TagFormat::kMp4},         {"webm", TagFormat::kMatroska},
    {"mkv", TagFormat::kMatroska},    {"jpg", TagFormat::kXmpInside},
    {"jpeg", TagFormat::kXmpInside},  {"png", TagFormat::kXmpInside},
    {"webp", TagFormat::kXmpInside},  {"tif", TagFormat::kXmpInside},
    {"tiff", TagFormat::kXmpInside},  {"gif", TagFormat::kGif},
    {"avif", TagFormat::kXmpSidecar}, {"heif", TagFormat::kXmpSidecar},
    {"heic", TagFormat::kXmpSidecar}, {"jxl", TagFormat::kXmpSidecar},
    {"bmp", TagFormat::kXmpSidecar},  {"tga", TagFormat::kXmpSidecar},
    {"ico", TagFormat::kXmpSidecar},
}};

/** ASCII lowercase: extensions are ASCII, and a locale is not wanted. */
std::string lowercase(std::string_view text) {
  std::string lower(text);
  std::ranges::transform(lower, lower.begin(), [](char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  });
  return lower;
}

/**
 * What follows the last dot of the file's name, as Qt's
 * QFileInfo::suffix() (the app's tagFormatOf() reads that): empty without
 * a dot.
 */
std::string_view suffixOf(std::string_view path) {
  const std::size_t slash = path.find_last_of('/');
  const std::string_view name =
      slash == std::string_view::npos ? path : path.substr(slash + 1);
  const std::size_t dot = name.find_last_of('.');
  return dot == std::string_view::npos ? std::string_view()
                                       : name.substr(dot + 1);
}

/** Qt's QString::trimmed() on UTF-8: ASCII white space off both ends. */
std::string_view trimmed(std::string_view text) {
  constexpr std::string_view kSpace{" \t\n\v\f\r"};
  const std::size_t first = text.find_first_not_of(kSpace);
  if (first == std::string_view::npos) return {};
  const std::size_t last = text.find_last_not_of(kSpace);
  return text.substr(first, last - first + 1);
}

/** A whole file's bytes; none when it can't be read. */
[[maybe_unused]] std::optional<std::string> bytesOf(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::string bytes{std::istreambuf_iterator<char>(in),
                    std::istreambuf_iterator<char>()};
  if (in.bad()) return std::nullopt;
  return bytes;
}

/** Nothing of a post: the file keeps no tags (the app's readTags()). */
[[maybe_unused]] std::optional<TagData> unlessEmpty(TagData data) {
  if (!data.post && data.tags.empty()) return std::nullopt;
  return data;
}

#if OWL_STL_TAGLIB
/**
 * An MP4's or a Matroska's: the app's QTMP_* properties (a TagLib MP4
 * freeform item, a Matroska SimpleTag), else Matroska's KEYWORDS.
 */
std::optional<TagData> readTagLib(const std::string& path, TagFormat format) {
  const std::optional<taglib::Properties> properties = taglib::properties(path);
  if (!properties) return std::nullopt;
  TagData data;
  data.post = taglib::first(*properties, kPostKey);
  if (const auto tags = properties->find(kTagsKey); tags != properties->end()) {
    for (const std::string& text : tags->second) {
      data.tags.push_back(tagFromText(text));
    }
  } else if (format == TagFormat::kMatroska) {
    for (const std::string& text : tagsOfKeywords(
             taglib::first(*properties, kKeywordsKey).value_or(""))) {
      data.tags.push_back(tagFromText(text));
    }
  }
  data.source = taglib::first(*properties, kSourceKey);
  data.md5 = taglib::first(*properties, kMd5Key);
  data.site = taglib::first(*properties, kSiteKey);
  data.id = taglib::first(*properties, kIdKey);
  return unlessEmpty(std::move(data));
}
#else
/** Without TagLib, an MP4's and a Matroska's tags are never read. */
std::optional<TagData> readTagLib(const std::string& /*path*/,
                                  TagFormat /*format*/) {
  return std::nullopt;
}
#endif

#if OWL_STL_EXIV2
/**
 * An XMP packet's: dc:subject (the tags' texts), the post as the app's
 * qtmp:post or dc:source, and the app's qtmp: fields. Keys go by the
 * prefix Exiv2 registered for the namespace: setUp() makes the app's
 * namespace qtmp, whatever prefix a packet wrote it with.
 */
std::optional<TagData> tagsOfXmp(const std::optional<exiv2::XmpValues>& xmp) {
  if (!xmp) return std::nullopt;
  TagData data;
  data.post = exiv2::first(*xmp, "Xmp.qtmp.post");
  if (!data.post) data.post = exiv2::first(*xmp, "Xmp.dc.source");
  if (const auto subjects = xmp->find("Xmp.dc.subject");
      subjects != xmp->end()) {
    for (const std::string& text : subjects->second) {
      data.tags.push_back(tagFromText(text));
    }
  }
  data.source = exiv2::first(*xmp, "Xmp.qtmp.source");
  data.md5 = exiv2::first(*xmp, "Xmp.qtmp.md5");
  data.site = exiv2::first(*xmp, "Xmp.qtmp.site");
  data.id = exiv2::first(*xmp, "Xmp.qtmp.id");
  return unlessEmpty(std::move(data));
}

/** The packet a file keeps outside Exiv2's reach (a GIF's, a sidecar's). */
std::optional<TagData> tagsOfPacket(const std::optional<std::string>& packet) {
  if (!packet) return std::nullopt;
  return tagsOfXmp(exiv2::decodeXmp(*packet));
}

/** A JPEG's, PNG's, WebP's or TIFF's: the XMP Exiv2 reads inside. */
std::optional<TagData> readXmpInside(const std::string& path) {
  return tagsOfXmp(exiv2::embeddedXmp(path));
}

/** A GIF's: its XMP extension's packet, which Exiv2 doesn't read. */
std::optional<TagData> readGif(const std::string& path) {
  const std::optional<std::string> gif = bytesOf(path);
  if (!gif) return std::nullopt;
  return tagsOfPacket(image::gifXmp(*gif));
}

/** An AVIF's, HEIF's, JPEG XL's...: the packet in the sidecar beside it. */
std::optional<TagData> readSidecar(const std::string& path) {
  return tagsOfPacket(bytesOf(sidecarOf(path)));
}
#else
/** Without Exiv2, no XMP is read: inside a picture, a GIF or a sidecar. */
std::optional<TagData> readXmpInside(const std::string& /*path*/) {
  return std::nullopt;
}
std::optional<TagData> readGif(const std::string& /*path*/) {
  return std::nullopt;
}
std::optional<TagData> readSidecar(const std::string& /*path*/) {
  return std::nullopt;
}
#endif

}  // namespace

std::string Tag::text() const { return ns.empty() ? name : ns + ':' + name; }

TagFormat tagFormatOf(std::string_view path) {
  const std::string suffix = lowercase(suffixOf(path));
  const auto found = std::ranges::find(kFormats, std::string_view(suffix),
                                       &FormatOf::extension);
  return found == kFormats.end() ? TagFormat::kNone : found->format;
}

std::string sidecarOf(std::string_view path) {
  return std::string(path) + ".xmp";
}

Tag tagFromText(std::string_view text) {
  const std::size_t colon = text.find(':');
  if (colon != std::string_view::npos && colon > 0) {
    const std::string_view prefix = text.substr(0, colon);
    if (std::ranges::contains(kTagNamespaces, prefix)) {
      return {.ns = std::string(prefix),
              .name = std::string(text.substr(colon + 1))};
    }
  }
  return {.ns = {}, .name = std::string(text)};
}

/**
 * As the app's tagsOfKeywords(): an empty name between two commas stays,
 * a trailing one does not.
 */
std::vector<std::string> tagsOfKeywords(std::string_view keywords) {
  std::vector<std::string> tags;
  std::string current;
  for (std::size_t i = 0; i < keywords.size(); ++i) {
    const char c = keywords[i];
    if (c == '\\' && i + 1 < keywords.size()) {
      current.push_back(keywords[++i]);
    } else if (c == ',') {
      tags.emplace_back(trimmed(current));
      current.clear();
    } else {
      current.push_back(c);
    }
  }
  if (!trimmed(current).empty()) tags.emplace_back(trimmed(current));
  return tags;
}

/**
 * By the extension, as writeTags() chose the place. The location's bytes
 * are the path as the file system has it (UTF-8 on Android).
 */
std::optional<TagData> readTags(std::string_view location) {
  if (location.empty() || isUrl(location)) return std::nullopt;
  const std::string path(location);
  const TagFormat format = tagFormatOf(path);
  switch (format) {
    case TagFormat::kMp4:
    case TagFormat::kMatroska:
      return readTagLib(path, format);
    case TagFormat::kXmpInside:
      return readXmpInside(path);
    case TagFormat::kGif:
      return readGif(path);
    case TagFormat::kXmpSidecar:
      return readSidecar(path);
    case TagFormat::kNone:
      break;
  }
  return std::nullopt;
}

void setUpXmp() {
#if OWL_STL_EXIV2
  exiv2::setUp();
#endif
}

void addTags(const TagData& tags, FileInfoData& file, MediaInfoData& media) {
  for (const Tag& tag : tags.tags) {
    std::string text = tag.text();
    if (!std::ranges::contains(media.tags, text)) {
      media.tags.push_back(std::move(text));
    }
  }
  if (!file.origin && tags.post) file.origin = tags.post;
}

}  // namespace stl::fileinfo

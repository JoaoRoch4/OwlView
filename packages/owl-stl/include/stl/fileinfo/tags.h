// SPDX-License-Identifier: BSD-3-Clause

// A file's tags (owl-stl::fileinfo): the one reader the info window reads
// them with, and later the tag search, the tag index and the tags-only
// window (the user, 2026-12-08: "as tags têm que estar funcionando
// sempre"). It reads back exactly what the OwlView's writeTags() writes
// (src/library/post/tagfile.h), each format in its own place: TagLib's
// properties in an MP4 or a Matroska, the XMP Exiv2 reads inside a JPEG,
// PNG, WebP or TIFF, a GIF's XMP application extension, and an XMP sidecar
// beside the formats nothing writes inside. The design is the OwlView's
// docs/superpowers/specs/2026-12-08-tags-design.md.

#ifndef STL_FILEINFO_TAGS_H
#define STL_FILEINFO_TAGS_H

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stl/fileinfo/file.h"

namespace stl::fileinfo {

/**
 * The namespaces a tag's text may name, as an image board's (Hydrus-style)
 * the OwlView keeps them. Any other prefix before a colon is part of a
 * general tag's name: re:zero is a general tag.
 */
inline constexpr std::array<std::string_view, 5> kTagNamespaces{
    "creator", "series", "character", "meta", "rating"};

/**
 * The OwlView's own XMP namespace, for what dc: has no field for (its
 * post, source, md5, site and id). The same text as the app's
 * OWL_XMP_NAMESPACE (src/core/addresses.h); a test keeps the two equal.
 */
inline constexpr std::string_view kOwlXmpNamespace =
    "https://qtmediaplayer.local/ns/1.0/";
/** The prefix the OwlView writes its XMP namespace with. */
inline constexpr std::string_view kOwlXmpPrefix = "qtmp";

/** A tag: a namespace (empty for a general tag) and its name. */
struct Tag {
  std::string ns;   /**< One of kTagNamespaces, or empty. */
  std::string name; /**< As the board writes it: blue_sky. */

  /** The tag as text: "ns:name", or the name alone for a general tag. */
  [[nodiscard]] std::string text() const;

  friend bool operator==(const Tag&, const Tag&) = default;
};

/** Where a file keeps its tags, by its extension (the app's tagFormatOf()). */
enum class TagFormat {
  kMp4,        /**< MP4, M4V, MOV: TagLib's MP4 items. */
  kMatroska,   /**< WebM, MKV: TagLib's Matroska SimpleTags. */
  kXmpInside,  /**< JPEG, PNG, WebP, TIFF: XMP, by Exiv2. */
  kGif,        /**< GIF: the XMP application extension. */
  kXmpSidecar, /**< AVIF, HEIF, HEIC, JXL, BMP, TGA, ICO: a sidecar. */
  kNone,       /**< Any other: no tags. */
};

/** What a file says of the post it came from, and its tags. */
struct TagData {
  std::vector<Tag> tags;             /**< In the file's order. */
  std::optional<std::string> post;   /**< The post's page: a URL. */
  std::optional<std::string> source; /**< Where the board says it came from. */
  std::optional<std::string> site;   /**< The board: rule34, gelbooru. */
  std::optional<std::string> id;     /**< The post's id on the board. */
  std::optional<std::string> md5;    /**< The board's md5 of the file. */
};

/** The format the file at path keeps its tags in, by its extension. */
[[nodiscard]] TagFormat tagFormatOf(std::string_view path);

/**
 * The sidecar a kXmpSidecar file keeps its tags in, beside it. Its name is
 * `<path>.xmp`.
 */
[[nodiscard]] std::string sidecarOf(std::string_view path);

/**
 * A tag from its text: namespaced only when the text starts with one of
 * kTagNamespaces and a colon (the app's postTagFromText()).
 */
[[nodiscard]] Tag tagFromText(std::string_view text);

/**
 * Matroska's KEYWORDS, split into the tags' texts: separated by commas, a
 * comma inside a name written `\,` and a backslash `\\` (the app's
 * keywordsOf()).
 */
[[nodiscard]] std::vector<std::string> tagsOfKeywords(
    std::string_view keywords);

/**
 * The tags and the post the file at location keeps, each format read where
 * writeTags() writes it. std::nullopt when it keeps neither, when location
 * is a URL (TagLib and Exiv2 read paths), when the file can't be read, or
 * when the library its format needs is switched off. Never throws.
 */
[[nodiscard]] std::optional<TagData> readTags(std::string_view location);

/**
 * Sets Exiv2's XMP up, once for the whole process: the toolkit and the
 * OwlView's namespace. readTags() calls it; an app that reads XMP on
 * several threads calls it first, at its start (Exiv2's initialize() is
 * not thread-safe). Nothing without Exiv2.
 */
void setUpXmp();

/**
 * tags into what an info window shows: each tag's text into media's tags,
 * once, and the post's page as file's origin when it has none.
 */
void addTags(const TagData& tags, FileInfoData& file, MediaInfoData& media);

}  // namespace stl::fileinfo

#endif  // STL_FILEINFO_TAGS_H

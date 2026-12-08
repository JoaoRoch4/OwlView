// SPDX-License-Identifier: BSD-3-Clause

// The vocabulary between an info window model (owl-stl::fileinfo) and the
// UI that draws it: the sections, the fields, and a field's raw value. The
// model decides what exists and in what order; the UI words and formats
// each field (translated, with its locale), so the same model serves a Qt
// window, a terminal or an editor.

#ifndef STL_FILEINFO_FIELD_H
#define STL_FILEINFO_FIELD_H

#include <chrono>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "stl/fileinfo/file.h"
#include "stl/fileinfo/present.h"
#include "stl/fileinfo/video/videoinfo.h"

namespace stl::fileinfo {

/** The window's sections, in the order Show() opens them. */
enum class Section {
  kHeader,    /**< Title, subtitle and the type chips. */
  kVideo,     /**< The video stream. */
  kColor,     /**< Pixels, colour and HDR. */
  kTracks,    /**< Audio, subtitle and data tracks. */
  kMovie,     /**< The movie's and the series' tags. */
  kContainer, /**< The container: duration, chapters, attachments. */
  kComment,
  kTags,
  kFile, /**< What the file system knows. */
};

/** Every field a model can show; each is one Show*() of the interfaces. */
enum class Field {
  // Header (FileInfoWindowModel).
  kTitle,
  kSubTitle,
  kType, /**< Kind. */
  kFileType,
  kFileExtension,
  // File.
  kOrigin,
  kCreatedDate,
  kModDate,
  kLastAccessDate,
  kSize,
  kFolder,
  kPath,
  kHidden,
  // Shared by media (MediaInfoWindowModel).
  kCopyright,
  kRating,
  kColorLabel,
  kCreatorTool,
  kComment,
  kTags, /**< const std::vector<std::string>*. */
  // Video: the container.
  kContainerType,
  kDuration,
  kOverallBitRate,
  kCreationTime,
  kChapter, /**< One per chapter: const video::Chapter*. */
  kAttachment,
  kProgram,
  kEncryption,
  kTimecode,
  // Video: the movie's tags.
  kArtist,
  kDirector,
  kComposer,
  kAlbumArtist,
  kShow,
  kSeason,
  kEpisode,
  kNetwork,
  kSynopsis,
  kGenre,
  kReleaseDate,
  kCoverArt, /**< const video::Cover*. */
  // Video: the stream.
  kVideoCodec,
  kCodecTag,
  kCodecProfile,
  kCodecLevel,
  kResolution, /**< Dimensions. */
  kAspectRatio,
  kFrameRate,
  kVariableFrameRate,
  kFrameCount,
  kScanType,
  kVideoBitRate,
  kRotation,
  kStereo3D,
  kSpherical,
  // Video: pixels, colour and HDR.
  kPixelFormat,
  kBitDepth,
  kChromaSubsampling,
  kChromaLocation,
  kColorRange,
  kColorPrimaries,
  kTransfer,
  kColorMatrix,
  kIccProfile, /**< Its size in bytes. */
  kHdrFormat,
  kMasteringDisplay,
  kMaxCll,
  kMaxFall,
  kDolbyVision,
  // Video: the other tracks, one field each.
  kAudioTrack,
  kSubtitleTrack,
  kDataTrack,
};

/** A picture's size. */
struct Dimensions {
  std::int64_t width = 0;
  std::int64_t height = 0;
  friend constexpr bool operator==(const Dimensions&,
                                   const Dimensions&) = default;
};

/**
 * A field's raw value: a number, a text, a time, or a pointer into the
 * model's data (valid while Show() runs) for what the UI lays out itself
 * (a track, a chapter, the tags).
 */
using FieldValue =
    std::variant<std::string, std::int64_t, double, bool, Fraction, Dimensions,
                 std::chrono::microseconds,
                 std::chrono::system_clock::time_point, Kind, video::ScanType,
                 video::ColorRange, video::HdrFormat,
                 const std::vector<std::string>*, const video::Chapter*,
                 const video::Attachment*, const video::Program*,
                 const video::Cover*, const video::MasteringDisplay*,
                 const video::DolbyVision*, const video::AudioTrack*,
                 const video::SubtitleTrack*, const video::DataTrack*>;

}  // namespace stl::fileinfo

#endif  // STL_FILEINFO_FIELD_H

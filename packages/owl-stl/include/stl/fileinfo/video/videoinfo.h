// SPDX-License-Identifier: BSD-3-Clause

// What a video file holds (owl-stl::fileinfo): the container, the video
// stream with its colour and HDR, the other tracks and the movie's tags,
// read by FFmpeg. Every field is std::optional and empty when the file
// does not have it (stl/fileinfo/present.h): a window draws a field only
// when it is set, and a section only when one of its fields is.

#ifndef STL_FILEINFO_VIDEO_VIDEOINFO_H
#define STL_FILEINFO_VIDEO_VIDEOINFO_H

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stl/fileinfo/present.h"
#include "stl/fileinfo/source.h"

namespace stl::fileinfo::video {

/** How a picture is scanned (FFmpeg's field_order). */
enum class ScanType {
  kProgressive,
  kInterlacedTopFirst,
  kInterlacedBottomFirst,
};

/** The quantisation range of the samples (FFmpeg's color_range). */
enum class ColorRange {
  kLimited, /**< 16–235: TV, nearly every video. */
  kFull,    /**< 0–255: PC, JPEG-like. */
};

/** The HDR a stream is, from its transfer and side data. */
enum class HdrFormat {
  kHdr10,       /**< PQ (SMPTE 2084), with or without static metadata. */
  kHlg,         /**< Hybrid log-gamma (ARIB STD-B67). */
  kDolbyVision, /**< A Dolby Vision configuration record. */
};

/** A track's dispositions; only the ones set mean anything. */
struct Disposition {
  bool isDefault = false;
  bool dub = false;
  bool original = false;
  bool comment = false;
  bool forced = false;
  bool hearingImpaired = false;
  bool visualImpaired = false;

  /** Whether any is set. */
  [[nodiscard]] constexpr bool any() const {
    return isDefault || dub || original || comment || forced ||
           hearingImpaired || visualImpaired;
  }
  friend constexpr bool operator==(const Disposition&,
                                   const Disposition&) = default;
};

/** A chapter: where it starts and ends, and its title when it has one. */
struct Chapter {
  std::chrono::microseconds start{0};
  std::optional<std::chrono::microseconds> end;
  std::optional<std::string> title;
};

/** A file attached to the container (Matroska: fonts, a cover). */
struct Attachment {
  std::optional<std::string> fileName;
  std::optional<std::string> mimeType;
  std::optional<std::int64_t> size; /**< Bytes. */
};

/** A program of a transport stream (a TV channel). */
struct Program {
  std::optional<std::string> serviceName;
  std::optional<std::string> serviceProvider;
};

/** The container, AVFormatContext. */
struct Container {
  std::optional<std::string> name;     /**< matroska,webm; mov,mp4,m4a... */
  std::optional<std::string> longName; /**< Matroska / WebM. */
  /**
   * The ISO BMFF major brand (mov/mp4's major_brand): isom, qt, and for a
   * picture in the same box, heic, mif1 or avif.
   */
  std::optional<std::string> brand;
  std::optional<std::chrono::microseconds> duration;
  std::optional<std::int64_t> bitRate;     /**< Bits per second, all streams. */
  std::optional<std::string> creationTime; /**< As written: ISO 8601. */
  std::optional<std::string> timecode;     /**< The start's SMPTE timecode. */
  std::optional<bool> encrypted;           /**< Set only when it is. */
  std::vector<Chapter> chapters;
  std::vector<Attachment> attachments;
  std::vector<Program> programs; /**< Only those with a name. */
};

/** The movie's and the series' tags (the container's metadata). */
struct Tags {
  std::optional<std::string> title;
  std::optional<std::string> subtitle;
  std::optional<std::string> artist;
  std::optional<std::string> director;
  std::optional<std::string> composer;
  std::optional<std::string> albumArtist;
  std::optional<std::string> show;
  std::optional<std::string> seasonNumber;
  std::optional<std::string> episodeId;
  std::optional<std::string> network;
  std::optional<std::string> synopsis; /**< description, or synopsis. */
  std::optional<std::string> genre;
  std::optional<std::string> date;
  std::optional<std::string> comment;
  std::optional<std::string> copyright;
  std::optional<std::string> encoder; /**< The software that wrote it. */
};

/** A cover picture (mp4 covr, an attached picture stream). */
struct Cover {
  std::optional<std::string> codec; /**< mjpeg, png. */
  std::optional<std::int64_t> width;
  std::optional<std::int64_t> height;
};

/** The mastering display of HDR10 static metadata (SMPTE ST 2086). */
struct MasteringDisplay {
  /** Red, green, blue as CIE 1931 x, y; when the file has them. */
  std::optional<std::array<std::array<double, 2>, 3>> primaries;
  std::optional<std::array<double, 2>> whitePoint;
  std::optional<double> minLuminance; /**< Nits. */
  std::optional<double> maxLuminance; /**< Nits. */
};

/** A Dolby Vision configuration record. */
struct DolbyVision {
  int profile = 0;
  int level = 0;
  bool rpu = false;         /**< Carries the dynamic metadata (RPU). */
  bool enhancement = false; /**< An enhancement layer. */
  bool baseLayer = false;
  /** The base layer's compatibility (0 none, 1 HDR10, 2 SDR, 4 HLG...). */
  std::optional<int> compatibility;
};

/** The video stream's HDR. */
struct Hdr {
  std::optional<HdrFormat> format;
  std::optional<MasteringDisplay> masteringDisplay;
  std::optional<std::int64_t> maxCll;  /**< Content light level, nits. */
  std::optional<std::int64_t> maxFall; /**< Frame-average light, nits. */
  std::optional<DolbyVision> dolbyVision;
};

/** The main video stream (AVCodecParameters and its side data). */
struct VideoStream {
  std::optional<std::string> codec;    /**< h264, hevc, av1. */
  std::optional<std::string> codecTag; /**< avc1, hvc1, hev1. */
  std::optional<std::string> profile;  /**< High, Main 10. */
  std::optional<int> level;            /**< As coded: 41 for H.264 4.1. */
  std::optional<std::int64_t> width;
  std::optional<std::int64_t> height;
  std::optional<Fraction> sampleAspect;  /**< The pixels' shape. */
  std::optional<Fraction> displayAspect; /**< The picture's shape. */
  std::optional<Fraction> frameRate;
  /** Set only when the average and the real rate differ: likely VFR. */
  std::optional<bool> variableFrameRate;
  std::optional<std::int64_t> frameCount;
  std::optional<ScanType> scanType;
  std::optional<std::int64_t> bitRate;
  std::optional<double> rotation;         /**< Clockwise degrees, [0, 360). */
  std::optional<std::string> stereo3d;    /**< side by side, top and bottom. */
  std::optional<std::string> spherical;   /**< equirectangular, cubemap. */
  std::optional<std::string> pixelFormat; /**< yuv420p10le. */
  std::optional<int> bitDepth;            /**< 8, 10, 12. */
  std::optional<std::string> chromaSubsampling; /**< 4:2:0. */
  std::optional<std::string> chromaLocation;    /**< left, topleft. */
  std::optional<ColorRange> colorRange;
  std::optional<std::string> colorPrimaries;  /**< bt709, bt2020. */
  std::optional<std::string> transfer;        /**< bt709, smpte2084. */
  std::optional<std::string> colorMatrix;     /**< bt709, bt2020nc. */
  std::optional<std::int64_t> iccProfileSize; /**< Bytes, when it has one. */
  Hdr hdr;
};

/** An audio track of a video. */
struct AudioTrack {
  int index = 0; /**< The stream's index in the container. */
  std::optional<std::string> codec;
  std::optional<std::string> profile; /**< LC, HE-AAC. */
  std::optional<std::string> language;
  std::optional<std::string> title;
  std::optional<std::string> channels; /**< stereo, 5.1(side). */
  std::optional<std::int64_t> sampleRate;
  std::optional<std::int64_t> bitRate;
  Disposition disposition;
};

/** A subtitle track. */
struct SubtitleTrack {
  int index = 0;
  std::optional<std::string> codec; /**< subrip, ass, hdmv_pgs_subtitle. */
  std::optional<std::string> language;
  std::optional<std::string> title;
  Disposition disposition;
};

/** A data track: a timecode (tmcd), telemetry (GoPro's gpmd). */
struct DataTrack {
  int index = 0;
  std::optional<std::string> codecTag;
  std::optional<std::string> handler; /**< The track's handler name. */
};

/** All a video file holds; each part empty when it has none of it. */
struct VideoInfoData {
  Container container;
  Tags tags;
  std::optional<VideoStream> video;
  std::optional<Cover> cover;
  std::vector<AudioTrack> audio;
  std::vector<SubtitleTrack> subtitles;
  std::vector<DataTrack> data;
};

/**
 * Reads what location (a path or a URL) holds with FFmpeg, from the
 * container and the streams' parameters only: nothing is decoded, so it
 * is cheap enough to run when Info opens. std::nullopt when FFmpeg cannot
 * open it. HDR10+ and closed captions, which need packets, are not read.
 */
[[nodiscard]] std::optional<VideoInfoData> probe(
    std::string_view location, const ProbeOptions& options = {});

}  // namespace stl::fileinfo::video

#endif  // STL_FILEINFO_VIDEO_VIDEOINFO_H

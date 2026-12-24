// SPDX-License-Identifier: BSD-3-Clause

#include "infowriter.h"

#include <owl/fileinfo/field.h>
#include <owl/fileinfo/fileinfowindowmodel.h>
#include <owl/fileinfo/image/imageinfowindowmodel.h>
#include <owl/fileinfo/mediainfowindowmodel.h>
#include <owl/fileinfo/video/videoinfowindowmodel.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QLocale>
#include <QStringList>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "timetext.h"

namespace owl::media::info {

namespace {

namespace fi = owl::fileinfo;
namespace video = owl::fileinfo::video;

/** The translation context of every text here. */
constexpr char kContext[] = "InfoPage";

/** text (a QT_TRANSLATE_NOOP of "InfoPage", or a name) in the app's language.
 */
QString say(const char* text) {
  return QCoreApplication::translate(kContext, text);
}

/** A QT_TRANSLATE_N_NOOP of "InfoPage" for n. */
QString sayCount(const char* text, int n) {
  return QCoreApplication::translate(kContext, text, nullptr, n);
}

/** The parts that have something, between dots: "HEVC · 4K". */
QString joined(const QStringList& parts) {
  QStringList present;
  for (const QString& part : parts) {
    if (!part.isEmpty()) present.append(part);
  }
  return present.join(QStringLiteral(" · "));
}

QString text(const std::optional<std::string>& value) {
  return value ? QString::fromStdString(*value) : QString();
}

// --- The fields ------------------------------------------------------------

/** How a value is worded, beyond what its type says. */
enum class Format {
  kPlain,     /**< As the file has it. */
  kCodec,     /**< hevc: HEVC. */
  kBytes,     /**< 4.2 GiB. */
  kBitRate,   /**< 38.4 Mb/s. */
  kNumber,    /**< In the locale: 3,621. */
  kLevel,     /**< As the codec counts it: 153 of HEVC is 5.1. */
  kStars,     /**< ★★★★☆. */
  kNits,      /**< 1000 nits. */
  kBits,      /**< 10 bits. */
  kRatio,     /**< 16:9. */
  kRate,      /**< 23.976 fps. */
  kPrimaries, /**< bt2020: BT.2020. */
  kTransfer,  /**< smpte2084: PQ. */
  kMatrix,    /**< bt2020nc: BT.2020 non-constant. */
  kFirstLine, /**< A comment; its peek is its first line. */
  kTaken,     /**< 2026-05-01 10:20:30, in the locale. */
  kMetres,    /**< 760 m. */
};

/** A field's label, how its value is worded, and how many there are. */
struct FieldWording {
  fi::Field field;
  /** QT_TRANSLATE_NOOP; a "%1" in it numbers a field that repeats. */
  const char* label;
  Format format = Format::kPlain;
  /** QT_TRANSLATE_N_NOOP: how many of it, in a section's peek. */
  const char* count = nullptr;
};

/** Every field, in the enum's order (the static_assert below). */
constexpr std::array kFields{
    FieldWording{fi::Field::kTitle, QT_TRANSLATE_NOOP("InfoPage", "Title")},
    FieldWording{fi::Field::kSubTitle,
                 QT_TRANSLATE_NOOP("InfoPage", "Subtitle")},
    FieldWording{fi::Field::kType, QT_TRANSLATE_NOOP("InfoPage", "Type")},
    FieldWording{fi::Field::kFileType,
                 QT_TRANSLATE_NOOP("InfoPage", "File type")},
    FieldWording{fi::Field::kFileExtension,
                 QT_TRANSLATE_NOOP("InfoPage", "Extension")},
    FieldWording{fi::Field::kOrigin, QT_TRANSLATE_NOOP("InfoPage", "Origin")},
    FieldWording{fi::Field::kCreatedDate,
                 QT_TRANSLATE_NOOP("InfoPage", "Created")},
    FieldWording{fi::Field::kModDate,
                 QT_TRANSLATE_NOOP("InfoPage", "Modified")},
    FieldWording{fi::Field::kLastAccessDate,
                 QT_TRANSLATE_NOOP("InfoPage", "Last opened")},
    FieldWording{fi::Field::kSize, QT_TRANSLATE_NOOP("InfoPage", "Size"),
                 Format::kBytes},
    FieldWording{fi::Field::kFolder, QT_TRANSLATE_NOOP("InfoPage", "Folder")},
    FieldWording{fi::Field::kPath, QT_TRANSLATE_NOOP("InfoPage", "Path")},
    FieldWording{fi::Field::kHidden, QT_TRANSLATE_NOOP("InfoPage", "Hidden")},
    FieldWording{fi::Field::kCopyright,
                 QT_TRANSLATE_NOOP("InfoPage", "Copyright")},
    FieldWording{fi::Field::kRating, QT_TRANSLATE_NOOP("InfoPage", "Rating"),
                 Format::kStars},
    FieldWording{fi::Field::kColorLabel,
                 QT_TRANSLATE_NOOP("InfoPage", "Color label")},
    FieldWording{fi::Field::kCreatorTool,
                 QT_TRANSLATE_NOOP("InfoPage", "Made with")},
    FieldWording{fi::Field::kComment, QT_TRANSLATE_NOOP("InfoPage", "Comment"),
                 Format::kFirstLine},
    FieldWording{fi::Field::kTags, QT_TRANSLATE_NOOP("InfoPage", "Tags"),
                 Format::kPlain, QT_TRANSLATE_N_NOOP("InfoPage", "%n tag(s)")},
    FieldWording{fi::Field::kContainerType,
                 QT_TRANSLATE_NOOP("InfoPage", "Format")},
    FieldWording{fi::Field::kDuration,
                 QT_TRANSLATE_NOOP("InfoPage", "Duration")},
    FieldWording{fi::Field::kOverallBitRate,
                 QT_TRANSLATE_NOOP("InfoPage", "Bit rate"), Format::kBitRate},
    FieldWording{fi::Field::kCreationTime,
                 QT_TRANSLATE_NOOP("InfoPage", "Recorded")},
    FieldWording{fi::Field::kChapter,
                 QT_TRANSLATE_NOOP("InfoPage", "Chapter %1"), Format::kPlain,
                 QT_TRANSLATE_N_NOOP("InfoPage", "%n chapter(s)")},
    FieldWording{fi::Field::kAttachment,
                 QT_TRANSLATE_NOOP("InfoPage", "Attachment %1"), Format::kPlain,
                 QT_TRANSLATE_N_NOOP("InfoPage", "%n attachment(s)")},
    FieldWording{fi::Field::kProgram,
                 QT_TRANSLATE_NOOP("InfoPage", "Program %1")},
    FieldWording{fi::Field::kEncryption,
                 QT_TRANSLATE_NOOP("InfoPage", "Encrypted")},
    FieldWording{fi::Field::kTimecode,
                 QT_TRANSLATE_NOOP("InfoPage", "Timecode")},
    FieldWording{fi::Field::kArtist, QT_TRANSLATE_NOOP("InfoPage", "Artist")},
    FieldWording{fi::Field::kDirector,
                 QT_TRANSLATE_NOOP("InfoPage", "Director")},
    FieldWording{fi::Field::kComposer,
                 QT_TRANSLATE_NOOP("InfoPage", "Composer")},
    FieldWording{fi::Field::kAlbumArtist,
                 QT_TRANSLATE_NOOP("InfoPage", "Album artist")},
    FieldWording{fi::Field::kShow, QT_TRANSLATE_NOOP("InfoPage", "Show")},
    FieldWording{fi::Field::kSeason, QT_TRANSLATE_NOOP("InfoPage", "Season")},
    FieldWording{fi::Field::kEpisode, QT_TRANSLATE_NOOP("InfoPage", "Episode")},
    FieldWording{fi::Field::kNetwork, QT_TRANSLATE_NOOP("InfoPage", "Network")},
    FieldWording{fi::Field::kSynopsis,
                 QT_TRANSLATE_NOOP("InfoPage", "Synopsis")},
    FieldWording{fi::Field::kGenre, QT_TRANSLATE_NOOP("InfoPage", "Genre")},
    FieldWording{fi::Field::kReleaseDate,
                 QT_TRANSLATE_NOOP("InfoPage", "Released")},
    FieldWording{fi::Field::kCoverArt, QT_TRANSLATE_NOOP("InfoPage", "Cover")},
    FieldWording{fi::Field::kVideoCodec, QT_TRANSLATE_NOOP("InfoPage", "Codec"),
                 Format::kCodec},
    FieldWording{fi::Field::kCodecTag,
                 QT_TRANSLATE_NOOP("InfoPage", "Codec tag")},
    FieldWording{fi::Field::kCodecProfile,
                 QT_TRANSLATE_NOOP("InfoPage", "Profile")},
    FieldWording{fi::Field::kCodecLevel, QT_TRANSLATE_NOOP("InfoPage", "Level"),
                 Format::kLevel},
    FieldWording{fi::Field::kResolution,
                 QT_TRANSLATE_NOOP("InfoPage", "Resolution")},
    FieldWording{fi::Field::kAspectRatio,
                 QT_TRANSLATE_NOOP("InfoPage", "Aspect ratio"), Format::kRatio},
    FieldWording{fi::Field::kFrameRate,
                 QT_TRANSLATE_NOOP("InfoPage", "Frame rate"), Format::kRate},
    FieldWording{fi::Field::kVariableFrameRate,
                 QT_TRANSLATE_NOOP("InfoPage", "Variable frame rate")},
    FieldWording{fi::Field::kFrameCount,
                 QT_TRANSLATE_NOOP("InfoPage", "Frames"), Format::kNumber},
    FieldWording{fi::Field::kScanType, QT_TRANSLATE_NOOP("InfoPage", "Scan")},
    FieldWording{fi::Field::kVideoBitRate,
                 QT_TRANSLATE_NOOP("InfoPage", "Bit rate"), Format::kBitRate},
    FieldWording{fi::Field::kRotation,
                 QT_TRANSLATE_NOOP("InfoPage", "Rotation")},
    FieldWording{fi::Field::kStereo3D, QT_TRANSLATE_NOOP("InfoPage", "3D")},
    FieldWording{fi::Field::kSpherical, QT_TRANSLATE_NOOP("InfoPage", "360°")},
    FieldWording{fi::Field::kPixelFormat,
                 QT_TRANSLATE_NOOP("InfoPage", "Pixel format")},
    FieldWording{fi::Field::kBitDepth,
                 QT_TRANSLATE_NOOP("InfoPage", "Bit depth"), Format::kBits},
    FieldWording{fi::Field::kChromaSubsampling,
                 QT_TRANSLATE_NOOP("InfoPage", "Chroma subsampling")},
    FieldWording{fi::Field::kChromaLocation,
                 QT_TRANSLATE_NOOP("InfoPage", "Chroma location")},
    FieldWording{fi::Field::kColorRange,
                 QT_TRANSLATE_NOOP("InfoPage", "Range")},
    FieldWording{fi::Field::kColorPrimaries,
                 QT_TRANSLATE_NOOP("InfoPage", "Primaries"),
                 Format::kPrimaries},
    FieldWording{fi::Field::kTransfer,
                 QT_TRANSLATE_NOOP("InfoPage", "Transfer"), Format::kTransfer},
    FieldWording{fi::Field::kColorMatrix,
                 QT_TRANSLATE_NOOP("InfoPage", "Matrix"), Format::kMatrix},
    FieldWording{fi::Field::kIccProfile,
                 QT_TRANSLATE_NOOP("InfoPage", "ICC profile"), Format::kBytes},
    FieldWording{fi::Field::kHdrFormat, QT_TRANSLATE_NOOP("InfoPage", "HDR")},
    FieldWording{fi::Field::kMasteringDisplay,
                 QT_TRANSLATE_NOOP("InfoPage", "Mastering")},
    FieldWording{fi::Field::kMaxCll, QT_TRANSLATE_NOOP("InfoPage", "MaxCLL"),
                 Format::kNits},
    FieldWording{fi::Field::kMaxFall, QT_TRANSLATE_NOOP("InfoPage", "MaxFALL"),
                 Format::kNits},
    FieldWording{fi::Field::kDolbyVision,
                 QT_TRANSLATE_NOOP("InfoPage", "Dolby Vision")},
    FieldWording{fi::Field::kAudioTrack,
                 QT_TRANSLATE_NOOP("InfoPage", "Audio %1"), Format::kPlain,
                 QT_TRANSLATE_N_NOOP("InfoPage", "%n audio")},
    FieldWording{fi::Field::kSubtitleTrack,
                 QT_TRANSLATE_NOOP("InfoPage", "Subtitle %1"), Format::kPlain,
                 QT_TRANSLATE_N_NOOP("InfoPage", "%n subtitle(s)")},
    FieldWording{fi::Field::kDataTrack,
                 QT_TRANSLATE_NOOP("InfoPage", "Data %1"), Format::kPlain,
                 QT_TRANSLATE_N_NOOP("InfoPage", "%n data track(s)")},
    FieldWording{fi::Field::kTaken, QT_TRANSLATE_NOOP("InfoPage", "Taken"),
                 Format::kTaken},
    FieldWording{fi::Field::kOrientation,
                 QT_TRANSLATE_NOOP("InfoPage", "Orientation")},
    FieldWording{fi::Field::kColorSpace,
                 QT_TRANSLATE_NOOP("InfoPage", "Color space")},
    FieldWording{fi::Field::kCameraMaker,
                 QT_TRANSLATE_NOOP("InfoPage", "Maker")},
    FieldWording{fi::Field::kCameraModel,
                 QT_TRANSLATE_NOOP("InfoPage", "Camera")},
    FieldWording{fi::Field::kLens, QT_TRANSLATE_NOOP("InfoPage", "Lens")},
    FieldWording{fi::Field::kExposureTime,
                 QT_TRANSLATE_NOOP("InfoPage", "Exposure")},
    FieldWording{fi::Field::kAperture,
                 QT_TRANSLATE_NOOP("InfoPage", "Aperture")},
    FieldWording{fi::Field::kIso, QT_TRANSLATE_NOOP("InfoPage", "ISO")},
    FieldWording{fi::Field::kFocalLength,
                 QT_TRANSLATE_NOOP("InfoPage", "Focal length")},
    FieldWording{fi::Field::kFocalLength35,
                 QT_TRANSLATE_NOOP("InfoPage", "Focal length (35 mm)")},
    FieldWording{fi::Field::kExposureBias,
                 QT_TRANSLATE_NOOP("InfoPage", "Exposure bias")},
    FieldWording{fi::Field::kExposureMode,
                 QT_TRANSLATE_NOOP("InfoPage", "Exposure mode")},
    FieldWording{fi::Field::kMetering,
                 QT_TRANSLATE_NOOP("InfoPage", "Metering")},
    FieldWording{fi::Field::kFlash, QT_TRANSLATE_NOOP("InfoPage", "Flash")},
    FieldWording{fi::Field::kWhiteBalance,
                 QT_TRANSLATE_NOOP("InfoPage", "White balance")},
    FieldWording{fi::Field::kLightSource,
                 QT_TRANSLATE_NOOP("InfoPage", "Light source")},
    FieldWording{fi::Field::kSubjectDistance,
                 QT_TRANSLATE_NOOP("InfoPage", "Subject distance")},
    FieldWording{fi::Field::kScene, QT_TRANSLATE_NOOP("InfoPage", "Scene")},
    FieldWording{fi::Field::kFocusPoint,
                 QT_TRANSLATE_NOOP("InfoPage", "Focus point")},
    FieldWording{fi::Field::kDigitalZoom,
                 QT_TRANSLATE_NOOP("InfoPage", "Digital zoom")},
    FieldWording{fi::Field::kSerialNumber,
                 QT_TRANSLATE_NOOP("InfoPage", "Serial number")},
    FieldWording{fi::Field::kCoordinates,
                 QT_TRANSLATE_NOOP("InfoPage", "Coordinates")},
    FieldWording{fi::Field::kAltitude,
                 QT_TRANSLATE_NOOP("InfoPage", "Altitude"), Format::kMetres},
    FieldWording{fi::Field::kDirection,
                 QT_TRANSLATE_NOOP("InfoPage", "Direction")},
    FieldWording{fi::Field::kSpot, QT_TRANSLATE_NOOP("InfoPage", "Location")},
    FieldWording{fi::Field::kCity, QT_TRANSLATE_NOOP("InfoPage", "City")},
    FieldWording{fi::Field::kRegion, QT_TRANSLATE_NOOP("InfoPage", "State")},
    FieldWording{fi::Field::kCountry, QT_TRANSLATE_NOOP("InfoPage", "Country")},
    // Its label is the datum's own (PageWriter::field()).
    FieldWording{fi::Field::kDetail, "", Format::kPlain,
                 QT_TRANSLATE_N_NOOP("InfoPage", "%n field(s)")},
};

constexpr std::size_t kFieldCount = kFields.size();

constexpr bool fieldsInOrder() {
  for (std::size_t i = 0; i < kFieldCount; ++i) {
    if (static_cast<std::size_t>(kFields[i].field) != i) return false;
  }
  return true;
}
// A field added to owl::fileinfo::Field needs its wording here.
static_assert(kFieldCount == static_cast<std::size_t>(fi::Field::kDetail) + 1);
static_assert(fieldsInOrder());

constexpr std::size_t indexOf(fi::Field field) {
  return static_cast<std::size_t>(field);
}

// --- The sections ----------------------------------------------------------

/** A section's title, whether it starts open, and what its peek says. */
struct SectionWording {
  fi::Section section;
  const char* title; /**< QT_TRANSLATE_NOOP. */
  bool open;         /**< Open when the window opens (the prototype). */
  /** The fields whose values, or count, make its peek; the first peeks. */
  std::array<fi::Field, 3> peek;
  std::size_t peeks;
};

constexpr std::array kSections{
    SectionWording{fi::Section::kHeader, "", true, {}, 0},
    SectionWording{fi::Section::kVideo,
                   QT_TRANSLATE_NOOP("InfoPage", "Video"),
                   true,
                   {fi::Field::kVideoCodec, fi::Field::kResolution},
                   2},
    SectionWording{fi::Section::kColor,
                   QT_TRANSLATE_NOOP("InfoPage", "Color and HDR"),
                   false,
                   {fi::Field::kHdrFormat, fi::Field::kColorPrimaries,
                    fi::Field::kTransfer},
                   3},
    SectionWording{fi::Section::kTracks,
                   QT_TRANSLATE_NOOP("InfoPage", "Tracks"),
                   true,
                   {fi::Field::kAudioTrack, fi::Field::kSubtitleTrack,
                    fi::Field::kDataTrack},
                   3},
    SectionWording{fi::Section::kMovie,
                   QT_TRANSLATE_NOOP("InfoPage", "Details"),
                   true,
                   {fi::Field::kShow, fi::Field::kDirector, fi::Field::kGenre},
                   3},
    SectionWording{fi::Section::kContainer,
                   QT_TRANSLATE_NOOP("InfoPage", "Container"),
                   false,
                   {fi::Field::kContainerType, fi::Field::kChapter},
                   2},
    SectionWording{fi::Section::kPicture,
                   QT_TRANSLATE_NOOP("InfoPage", "Picture"),
                   true,
                   {fi::Field::kResolution, fi::Field::kTaken},
                   2},
    SectionWording{fi::Section::kCamera,
                   QT_TRANSLATE_NOOP("InfoPage", "Camera"),
                   true,
                   {fi::Field::kCameraModel, fi::Field::kExposureTime,
                    fi::Field::kAperture},
                   3},
    SectionWording{fi::Section::kPlace,
                   QT_TRANSLATE_NOOP("InfoPage", "Place"),
                   true,
                   {fi::Field::kCity, fi::Field::kCoordinates},
                   2},
    SectionWording{fi::Section::kComment,
                   QT_TRANSLATE_NOOP("InfoPage", "Comment"),
                   true,
                   {fi::Field::kComment},
                   1},
    SectionWording{fi::Section::kTags,
                   QT_TRANSLATE_NOOP("InfoPage", "Tags"),
                   true,
                   {fi::Field::kTags},
                   1},
    SectionWording{fi::Section::kMetadata,
                   QT_TRANSLATE_NOOP("InfoPage", "All metadata"),
                   false,
                   {fi::Field::kDetail},
                   1},
    SectionWording{fi::Section::kFile,
                   QT_TRANSLATE_NOOP("InfoPage", "File"),
                   false,
                   {fi::Field::kFolder},
                   1},
};

constexpr bool sectionsInOrder() {
  for (std::size_t i = 0; i < kSections.size(); ++i) {
    if (static_cast<std::size_t>(kSections[i].section) != i) return false;
  }
  return true;
}
static_assert(kSections.size() ==
              static_cast<std::size_t>(fi::Section::kFile) + 1);
static_assert(sectionsInOrder());

/** The header's line of facts, and its chips, in order. */
constexpr std::array kFacts{fi::Field::kDuration, fi::Field::kResolution,
                            fi::Field::kFrameRate, fi::Field::kSize};
constexpr std::array kChips{fi::Field::kFileExtension, fi::Field::kHdrFormat,
                            fi::Field::kVideoCodec};

// --- Names -----------------------------------------------------------------

/** A name as FFmpeg writes it, and as people say it. */
struct Name {
  std::string_view raw;
  const char* text; /**< A QT_TRANSLATE_NOOP where it has words. */
};

constexpr std::array kCodecNames{
    Name{"aac", "AAC"},
    Name{"ac3", "AC-3"},
    Name{"alac", "ALAC"},
    Name{"ass", "ASS"},
    Name{"av1", "AV1"},
    Name{"dts", "DTS"},
    Name{"dvb_subtitle", "DVB"},
    Name{"eac3", "E-AC-3"},
    Name{"flac", "FLAC"},
    Name{"h264", "H.264"},
    Name{"hdmv_pgs_subtitle", "PGS"},
    Name{"hevc", "HEVC"},
    Name{"mjpeg", "JPEG"},
    Name{"mov_text", "MP4 text"},
    Name{"mp2", "MP2"},
    Name{"mp3", "MP3"},
    Name{"mpeg2video", "MPEG-2"},
    Name{"mpeg4", "MPEG-4"},
    Name{"opus", "Opus"},
    Name{"pcm_s16le", "PCM"},
    Name{"png", "PNG"},
    Name{"prores", "ProRes"},
    Name{"subrip", "SubRip"},
    Name{"truehd", "TrueHD"},
    Name{"vorbis", "Vorbis"},
    Name{"vp8", "VP8"},
    Name{"vp9", "VP9"},
    Name{"webp", "WebP"},
    Name{"webvtt", "WebVTT"},
};

constexpr std::array kPrimariesNames{
    Name{"bt2020", "BT.2020"},  Name{"bt470bg", "BT.601 PAL"},
    Name{"bt709", "BT.709"},    Name{"smpte170m", "BT.601 NTSC"},
    Name{"smpte431", "DCI-P3"}, Name{"smpte432", "Display P3"},
};

constexpr std::array kTransferNames{
    Name{"arib-std-b67", "HLG"},
    Name{"bt709", "BT.709"},
    Name{"gamma22", "Gamma 2.2"},
    Name{"iec61966-2-1", "sRGB"},
    Name{"linear", QT_TRANSLATE_NOOP("InfoPage", "Linear")},
    Name{"smpte170m", "BT.601"},
    Name{"smpte2084", "PQ"},
};

constexpr std::array kMatrixNames{
    Name{"bt2020c", QT_TRANSLATE_NOOP("InfoPage", "BT.2020 constant")},
    Name{"bt2020nc", QT_TRANSLATE_NOOP("InfoPage", "BT.2020 non-constant")},
    Name{"bt470bg", "BT.601"},
    Name{"bt709", "BT.709"},
    Name{"gbr", "RGB"},
    Name{"smpte170m", "BT.601"},
};

constexpr std::array kChannelNames{
    Name{"5.1", "5.1"},
    Name{"5.1(side)", "5.1"},
    Name{"7.1", "7.1"},
    Name{"mono", QT_TRANSLATE_NOOP("InfoPage", "mono")},
    Name{"stereo", QT_TRANSLATE_NOOP("InfoPage", "stereo")},
};

/** raw as people say it, from names; raw itself when it has no name there. */
template <std::size_t N>
QString nameOf(const std::array<Name, N>& names, std::string_view raw) {
  const auto found = std::ranges::find(names, raw, &Name::raw);
  return found != names.end()
             ? say(found->text)
             : QString::fromUtf8(raw.data(),
                                 static_cast<qsizetype>(raw.size()));
}

QString codecName(const std::optional<std::string>& raw) {
  return raw ? nameOf(kCodecNames, *raw) : QString();
}

constexpr std::array kScanTexts{
    QT_TRANSLATE_NOOP("InfoPage", "Progressive"),
    QT_TRANSLATE_NOOP("InfoPage", "Interlaced, top field first"),
    QT_TRANSLATE_NOOP("InfoPage", "Interlaced, bottom field first"),
};
constexpr std::array kRangeTexts{
    QT_TRANSLATE_NOOP("InfoPage", "Limited (TV)"),
    QT_TRANSLATE_NOOP("InfoPage", "Full (PC)"),
};
constexpr std::array kHdrTexts{"HDR10", "HLG", "Dolby Vision"};
static_assert(
    kScanTexts.size() ==
    static_cast<std::size_t>(video::ScanType::kInterlacedBottomFirst) + 1);
static_assert(kRangeTexts.size() ==
              static_cast<std::size_t>(video::ColorRange::kFull) + 1);
static_assert(kHdrTexts.size() ==
              static_cast<std::size_t>(video::HdrFormat::kDolbyVision) + 1);

/** A track's disposition, worded. */
struct DispositionWord {
  bool video::Disposition::* flag;
  const char* text;
};
constexpr std::array kDispositionWords{
    DispositionWord{&video::Disposition::isDefault,
                    QT_TRANSLATE_NOOP("InfoPage", "default")},
    DispositionWord{&video::Disposition::forced,
                    QT_TRANSLATE_NOOP("InfoPage", "forced")},
    DispositionWord{&video::Disposition::original,
                    QT_TRANSLATE_NOOP("InfoPage", "original")},
    DispositionWord{&video::Disposition::dub,
                    QT_TRANSLATE_NOOP("InfoPage", "dubbed")},
    DispositionWord{&video::Disposition::comment,
                    QT_TRANSLATE_NOOP("InfoPage", "commentary")},
    DispositionWord{&video::Disposition::hearingImpaired,
                    QT_TRANSLATE_NOOP("InfoPage", "for the deaf")},
    DispositionWord{&video::Disposition::visualImpaired,
                    QT_TRANSLATE_NOOP("InfoPage", "audio description")},
};

QString dispositionText(const video::Disposition& disposition) {
  QStringList words;
  for (const DispositionWord& word : kDispositionWords) {
    if (disposition.*word.flag) words.append(say(word.text));
  }
  return words.join(QStringLiteral(", "));
}

/**
 * A language code (ISO 639: por, en) by its own name, as a track menu shows
 * it: Português, English. The code itself when Qt does not know it.
 */
QString languageName(const std::optional<std::string>& code) {
  if (!code) return {};
  const QString raw = QString::fromStdString(*code);
  const QLocale::Language language = QLocale::codeToLanguage(raw);
  if (language == QLocale::AnyLanguage || language == QLocale::C) return raw;
  QString name = QLocale(language).nativeLanguageName();
  if (name.isEmpty()) name = QLocale::languageToString(language);
  if (!name.isEmpty()) name[0] = name[0].toUpper();
  return name;
}

// --- Numbers ---------------------------------------------------------------

QString bitRateText(std::int64_t bits) {
  const QLocale locale;
  return bits >= 1'000'000 ? say(QT_TRANSLATE_NOOP("InfoPage", "%1 Mb/s"))
                                 .arg(locale.toString(
                                     static_cast<double>(bits) / 1e6, 'f', 1))
                           : say(QT_TRANSLATE_NOOP("InfoPage", "%1 kb/s"))
                                 .arg(locale.toString((bits + 500) / 1000));
}

QString clockOf(std::chrono::microseconds time) {
  return owl::presentation::ui::clockText(
      std::chrono::duration_cast<std::chrono::milliseconds>(time).count());
}

QString dateText(std::chrono::system_clock::time_point time) {
  return QLocale().toString(
      QDateTime::fromStdTimePoint(
          std::chrono::time_point_cast<std::chrono::milliseconds>(time))
          .toLocalTime(),
      QLocale::ShortFormat);
}

/** How a codec's coded level reads: the divisor of its level_idc. */
struct LevelScale {
  std::string_view codec;
  double divisor;
};
constexpr std::array kLevelScales{
    LevelScale{"h264", 10.0},
    LevelScale{"hevc", 30.0},
    LevelScale{"vp9", 10.0},
};

/** level as codec counts it: 41 of H.264 is 4.1, 153 of HEVC 5.1. */
QString levelText(std::string_view codec, std::int64_t level) {
  const QLocale locale;
  if (codec == "av1") {
    // seq_level_idx: 2 + idx / 4, then idx % 4 (8 is 4.0).
    return QStringLiteral("%1.%2").arg(2 + level / 4).arg(level % 4);
  }
  const auto scale = std::ranges::find(kLevelScales, codec, &LevelScale::codec);
  return scale != kLevelScales.end()
             ? locale.toString(static_cast<double>(level) / scale->divisor, 'g',
                               3)
             : locale.toString(level);
}

/** A picture's height as people say it: 4K, 1080p. */
QString shortResolution(fi::Dimensions size) {
  const std::int64_t lines = std::min(size.width, size.height);
  if (lines >= 4320) return QStringLiteral("8K");
  if (lines >= 2160) return QStringLiteral("4K");
  return QStringLiteral("%1p").arg(lines);
}

QString dimensionsText(fi::Dimensions size) {
  // Without the locale's thousands: 3840 × 2160, as every player writes it.
  return QStringLiteral("%1 × %2").arg(size.width).arg(size.height);
}

// --- The structured fields -------------------------------------------------

QString chapterText(const video::Chapter& chapter) {
  const QString span = chapter.end
                           ? QStringLiteral("%1–%2").arg(clockOf(chapter.start),
                                                         clockOf(*chapter.end))
                           : clockOf(chapter.start);
  return joined({span, text(chapter.title)});
}

QString attachmentText(const video::Attachment& attachment) {
  return joined({text(attachment.fileName), text(attachment.mimeType),
                 attachment.size ? QLocale().formattedDataSize(*attachment.size)
                                 : QString()});
}

QString programText(const video::Program& program) {
  return joined({text(program.serviceName), text(program.serviceProvider)});
}

QString coverText(const video::Cover& cover) {
  return joined(
      {codecName(cover.codec),
       cover.width && cover.height
           ? dimensionsText({.width = *cover.width, .height = *cover.height})
           : QString()});
}

QString masteringText(const video::MasteringDisplay& display) {
  const QLocale locale;
  if (display.minLuminance && display.maxLuminance) {
    return say(QT_TRANSLATE_NOOP("InfoPage", "%1–%2 nits"))
        .arg(locale.toString(*display.minLuminance, 'g', 4),
             locale.toString(*display.maxLuminance, 'g', 5));
  }
  if (!display.primaries) return {};
  // Without its luminance, where its red, green and blue are (CIE 1931).
  QStringList points;
  for (const auto& [x, y] : *display.primaries) {
    points.append(QStringLiteral("%1, %2").arg(locale.toString(x, 'f', 3),
                                               locale.toString(y, 'f', 3)));
  }
  return points.join(QStringLiteral(" · "));
}

QString dolbyVisionText(const video::DolbyVision& dv) {
  const QString profile =
      dv.compatibility
          ? QStringLiteral("%1.%2").arg(dv.profile).arg(*dv.compatibility)
          : QString::number(dv.profile);
  QStringList layers;
  if (dv.baseLayer) layers.append(QStringLiteral("BL"));
  if (dv.enhancement) layers.append(QStringLiteral("EL"));
  if (dv.rpu) layers.append(QStringLiteral("RPU"));
  return joined(
      {say(QT_TRANSLATE_NOOP("InfoPage", "Profile %1")).arg(profile),
       dv.level > 0
           ? say(QT_TRANSLATE_NOOP("InfoPage", "level %1")).arg(dv.level)
           : QString(),
       layers.join(QLatin1Char('+'))});
}

QString audioTrackText(const video::AudioTrack& track) {
  const QString channels =
      track.channels ? nameOf(kChannelNames, *track.channels) : QString();
  return joined(
      {languageName(track.language), text(track.title),
       QStringList{codecName(track.codec), text(track.profile), channels}
           .join(QLatin1Char(' '))
           .simplified(),
       track.sampleRate
           ? say(QT_TRANSLATE_NOOP("InfoPage", "%1 kHz"))
                 .arg(QLocale().toString(
                     static_cast<double>(*track.sampleRate) / 1000.0, 'g', 4))
           : QString(),
       track.bitRate ? bitRateText(*track.bitRate) : QString(),
       dispositionText(track.disposition)});
}

QString subtitleTrackText(const video::SubtitleTrack& track) {
  return joined({languageName(track.language), text(track.title),
                 codecName(track.codec), dispositionText(track.disposition)});
}

/**
 * A place as a map takes it when pasted: -23.55050, -46.63330, the same in
 * every language.
 */
QString placeText(const fi::image::Place& place) {
  constexpr int kDecimals = 5;  // About a metre.
  return QStringLiteral("%1, %2").arg(
      QString::number(place.latitude, 'f', kDecimals),
      QString::number(place.longitude, 'f', kDecimals));
}

/** "2026-05-01 10:20:30 -03:00" in the locale; as it is when it's no date. */
QString takenText(const QString& taken) {
  constexpr qsizetype kDateTime = 19;
  const QDateTime when =
      QDateTime::fromString(taken.first(std::min(taken.size(), kDateTime)),
                            QStringLiteral("yyyy-MM-dd HH:mm:ss"));
  if (!when.isValid()) return taken;
  // The camera's own clock, never moved to this phone's zone.
  return QLocale().toString(when, QLocale::ShortFormat) +
         taken.sliced(kDateTime);
}

QString dataTrackText(const video::DataTrack& track) {
  return joined({text(track.handler), text(track.codecTag)});
}

template <typename... F>
struct Overloaded : F... {
  using F::operator()...;
};

// --- The page --------------------------------------------------------------

/**
 * Collects what a model shows into an InfoPage: the header's fields into the
 * header, the others into rows of the open section, worded as they come
 * (the pointers in a FieldValue live only while Show() runs).
 */
class PageWriter {
 public:
  void begin(fi::Section section) {
    inHeader_ = section == fi::Section::kHeader;
    if (inHeader_) return;
    const SectionWording& wording =
        kSections[static_cast<std::size_t>(section)];
    page_.sections.append({.section = static_cast<int>(section),
                           .title = say(wording.title),
                           .peek = {},
                           .open = wording.open,
                           .rows = {},
                           .chips = {}});
  }

  void end() {
    // A section none of whose fields had anything to say is not there.
    if (!inHeader_ && !page_.sections.isEmpty() &&
        page_.sections.back().rows.isEmpty() &&
        page_.sections.back().chips.isEmpty()) {
      page_.sections.removeLast();
    }
    inHeader_ = false;
  }

  void field(fi::Field field, const fi::FieldValue& value) {
    const std::size_t i = indexOf(field);
    if (const auto* tags =
            std::get_if<const std::vector<std::string>*>(&value)) {
      addChips(i, **tags);
      return;
    }
    const QString worded = wordOf(kFields[i], value);
    // Nothing to say is no row (the rule of gold).
    if (worded.isEmpty()) return;
    ++seen_[i];
    if (first_[i].isEmpty()) first_[i] = worded;
    if (inHeader_ || page_.sections.isEmpty()) return;
    const auto* detail = std::get_if<const fi::image::Detail*>(&value);
    QString label = detail ? QString::fromStdString((*detail)->label)
                           : say(kFields[i].label);
    if (!detail && label.contains(QLatin1String("%1"))) {
      label = label.arg(seen_[i]);
    }
    page_.sections.back().rows.append({.label = label, .value = worded});
  }

  /** The page, with its header, the sections' peeks and which are open. */
  InfoPage finish() {
    page_.title = first_[indexOf(fi::Field::kTitle)];
    page_.subtitle = first_[indexOf(fi::Field::kSubTitle)];
    QStringList facts;
    for (fi::Field fact : kFacts) facts.append(first_[indexOf(fact)]);
    page_.facts = joined(facts);
    for (fi::Field chip : kChips) {
      const QString text = first_[indexOf(chip)];
      if (!text.isEmpty()) page_.chips.append(text.toUpper());
    }
    addFileType();
    for (InfoPageSection& section : page_.sections) {
      section.peek =
          peekOf(kSections[static_cast<std::size_t>(section.section)]);
    }
    // A window of one section opens it: nothing else is there to see.
    if (page_.sections.size() == 1) page_.sections.front().open = true;
    return page_;
  }

 private:
  /**
   * The file's type (a MIME name) comes with the header, but it is a fact of
   * the file: the File section's last row, that section made for it if the
   * file system said nothing else.
   */
  void addFileType() {
    const QString type = first_[indexOf(fi::Field::kFileType)];
    if (type.isEmpty()) return;
    const int file = static_cast<int>(fi::Section::kFile);
    if (page_.sections.isEmpty() || page_.sections.back().section != file) {
      begin(fi::Section::kFile);
    }
    page_.sections.back().rows.append(
        {.label = say(kFields[indexOf(fi::Field::kFileType)].label),
         .value = type});
  }

  void addChips(std::size_t i, const std::vector<std::string>& tags) {
    if (page_.sections.isEmpty() || inHeader_) return;
    for (const std::string& tag : tags) {
      if (tag.empty()) continue;
      page_.sections.back().chips.append(QString::fromStdString(tag));
      ++seen_[i];
    }
  }

  /** What a section shows closed: its peek fields' values, or how many. */
  QString peekOf(const SectionWording& wording) const {
    QStringList parts;
    for (std::size_t p = 0; p < wording.peeks; ++p) {
      const std::size_t i = indexOf(wording.peek[p]);
      if (seen_[i] == 0) continue;
      parts.append(kFields[i].count != nullptr
                       ? sayCount(kFields[i].count, seen_[i])
                       : peekText(wording.peek[p], first_[i]));
    }
    return joined(parts);
  }

  /** A field's value made short for a peek. */
  QString peekText(fi::Field field, const QString& value) const {
    switch (field) {
      case fi::Field::kResolution:
        return resolution_ ? shortResolution(*resolution_) : value;
      case fi::Field::kComment:
        return value.section(QLatin1Char('\n'), 0, 0);
      default:
        return value;
    }
  }

  QString wordOf(const FieldWording& wording, const fi::FieldValue& value) {
    return std::visit(
        Overloaded{
            [&](const std::string& s) { return stringText(wording, s); },
            [&](std::int64_t n) { return numberText(wording, n); },
            [&](double number) {
              const QString text = QLocale().toString(number, 'g', 5);
              return wording.format == Format::kMetres
                         ? QStringLiteral("%1 m").arg(text)
                         : QStringLiteral("%1°").arg(text);
            },
            [](bool set) {
              return set ? say(QT_TRANSLATE_NOOP("InfoPage", "Yes"))
                         : QString();
            },
            [&](fi::Fraction f) {
              return wording.format == Format::kRatio
                         ? QStringLiteral("%1:%2").arg(f.num).arg(f.den)
                         : say(QT_TRANSLATE_NOOP("InfoPage", "%1 fps"))
                               .arg(QLocale().toString(f.value(), 'g', 5));
            },
            [&](fi::Dimensions size) {
              resolution_ = size;
              return dimensionsText(size);
            },
            [](std::chrono::microseconds time) { return clockOf(time); },
            [](std::chrono::system_clock::time_point time) {
              return dateText(time);
            },
            // The kind is the window's, not a line of it.
            [](fi::Kind) { return QString(); },
            [](video::ScanType scan) {
              return say(kScanTexts[static_cast<std::size_t>(scan)]);
            },
            [](video::ColorRange range) {
              return say(kRangeTexts[static_cast<std::size_t>(range)]);
            },
            [](video::HdrFormat hdr) {
              return QString::fromLatin1(
                  kHdrTexts[static_cast<std::size_t>(hdr)]);
            },
            [](const std::vector<std::string>*) { return QString(); },
            [](const video::Chapter* c) { return chapterText(*c); },
            [](const video::Attachment* a) { return attachmentText(*a); },
            [](const video::Program* p) { return programText(*p); },
            [](const video::Cover* c) { return coverText(*c); },
            [](const video::MasteringDisplay* m) { return masteringText(*m); },
            [](const video::DolbyVision* d) { return dolbyVisionText(*d); },
            [](const video::AudioTrack* t) { return audioTrackText(*t); },
            [](const video::SubtitleTrack* t) { return subtitleTrackText(*t); },
            [](const video::DataTrack* t) { return dataTrackText(*t); },
            [](const fi::image::Place* p) { return placeText(*p); },
            [](const fi::image::Detail* d) {
              return QString::fromStdString(d->value).simplified();
            },
        },
        value);
  }

  QString stringText(const FieldWording& wording, const std::string& value) {
    switch (wording.format) {
      case Format::kCodec:
        // Kept raw for the level that comes after it (kCodecLevel).
        codec_ = value;
        return nameOf(kCodecNames, value);
      case Format::kPrimaries:
        return nameOf(kPrimariesNames, value);
      case Format::kTransfer:
        return nameOf(kTransferNames, value);
      case Format::kMatrix:
        return nameOf(kMatrixNames, value);
      case Format::kTaken:
        return takenText(QString::fromStdString(value));
      default:
        return QString::fromStdString(value).trimmed();
    }
  }

  QString numberText(const FieldWording& wording, std::int64_t n) const {
    const QLocale locale;
    switch (wording.format) {
      case Format::kBytes:
        return locale.formattedDataSize(n);
      case Format::kBitRate:
        return bitRateText(n);
      case Format::kLevel:
        return levelText(codec_, n);
      case Format::kStars: {
        const auto stars =
            static_cast<qsizetype>(std::clamp<std::int64_t>(n, 0, 5));
        return QString(stars, QChar(u'★')) + QString(5 - stars, QChar(u'☆'));
      }
      case Format::kNits:
        return say(QT_TRANSLATE_NOOP("InfoPage", "%1 nits"))
            .arg(locale.toString(n));
      case Format::kBits:
        return say(QT_TRANSLATE_NOOP("InfoPage", "%1 bits")).arg(n);
      default:
        return locale.toString(n);
    }
  }

  InfoPage page_;
  bool inHeader_ = false;
  std::array<QString, kFieldCount> first_; /**< Each field's first value. */
  std::array<int, kFieldCount> seen_{};    /**< How many of each field. */
  std::optional<fi::Dimensions> resolution_;
  std::string codec_; /**< The video's codec, raw: its level needs it. */
};

/**
 * A file's page with the tags it keeps, for one no reader says more of (a
 * GIF, a picture Exiv2 can't open): the header, the tags, the File section,
 * kSections' order.
 */
class TaggedFileModel : public fi::MediaInfoWindowModel {
 public:
  using fi::MediaInfoWindowModel::MediaInfoWindowModel;

  int Show() override {
    resetShown();
    ShowHeader();
    ShowTagsSubMenuIfHave();
    ShowFileSectionIfHave();
    return shown();
  }
};

/** A model whose UI hooks write a page. */
template <typename Model>
class Writer final : public Model {
 public:
  using Model::Model;

  InfoPage write() {
    Model::Show();
    return writer_.finish();
  }

 private:
  void BeginSection(fi::Section section) override { writer_.begin(section); }
  void EndSection() override { writer_.end(); }
  void ShowField(fi::Field field, const fi::FieldValue& value) override {
    writer_.field(field, value);
  }

  PageWriter writer_;
};

}  // namespace

InfoPage pageOf(const owl::fileinfo::FileInfoData& file) {
  return Writer<fi::FileInfoWindowModel>(file).write();
}

InfoPage pageOf(const owl::fileinfo::FileInfoData& file,
                const owl::fileinfo::MediaInfoData& media) {
  return Writer<TaggedFileModel>(file, media).write();
}

InfoPage pageOf(const owl::fileinfo::FileInfoData& file,
                const owl::fileinfo::MediaInfoData& media,
                const owl::fileinfo::video::VideoInfoData& video,
                const owl::fileinfo::image::ImageInfoData& shot) {
  return Writer<video::VideoInfoWindowModel>(file, media, video, shot).write();
}

InfoPage pageOf(const owl::fileinfo::FileInfoData& file,
                const owl::fileinfo::MediaInfoData& media,
                const owl::fileinfo::image::ImageInfoData& picture) {
  return Writer<fi::image::ImageInfoWindowModel>(file, media, picture).write();
}

QString textOf(const InfoPage& page) {
  QStringList blocks;
  QStringList head;
  for (const QString& line : {page.title, page.subtitle, page.facts}) {
    if (!line.isEmpty()) head.append(line);
  }
  if (!page.chips.isEmpty()) {
    head.append(page.chips.join(QStringLiteral(" · ")));
  }
  if (!head.isEmpty()) blocks.append(head.join(QLatin1Char('\n')));
  for (const InfoPageSection& section : page.sections) {
    QStringList lines{section.title};
    for (const owl::presentation::ui::InfoRow& row : section.rows) {
      lines.append(row.label + QStringLiteral(": ") + row.value);
    }
    if (!section.chips.isEmpty()) {
      lines.append(section.chips.join(QStringLiteral(", ")));
    }
    blocks.append(lines.join(QLatin1Char('\n')));
  }
  return blocks.join(QStringLiteral("\n\n"));
}

}  // namespace owl::media::info

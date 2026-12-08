// SPDX-License-Identifier: BSD-3-Clause

// stl::fileinfo::video::probe(): a video's container, streams and tags,
// from FFmpeg's parameters and coded side data. Every value goes through
// the wrapper (ffmpeg/avinput.h) or stl/fileinfo/present.h, so a sentinel
// never reaches VideoInfoData.

#include "stl/fileinfo/video/videoinfo.h"

extern "C" {
#include <libavutil/channel_layout.h>
#include <libavutil/display.h>
#include <libavutil/dovi_meta.h>
#include <libavutil/mastering_display_metadata.h>
#include <libavutil/pixdesc.h>
#include <libavutil/spherical.h>
#include <libavutil/stereo3d.h>
}

#include <array>
#include <bit>
#include <cmath>
#include <numeric>
#include <span>
#include <string>

#include "../ffmpeg/avinput.h"

namespace stl::fileinfo::video {

namespace {

namespace av = stl::fileinfo::ffmpeg;

/** A rational of FFmpeg's metadata as a double; none for x/0. */
std::optional<double> real(AVRational value) {
  if (value.den == 0) return std::nullopt;
  return av_q2d(value);
}

/** The flags of a stream's disposition this window shows. */
Disposition dispositionOf(const AVStream& stream) {
  const int flags = stream.disposition;
  return {
      .isDefault = (flags & AV_DISPOSITION_DEFAULT) != 0,
      .dub = (flags & AV_DISPOSITION_DUB) != 0,
      .original = (flags & AV_DISPOSITION_ORIGINAL) != 0,
      .comment = (flags & AV_DISPOSITION_COMMENT) != 0,
      .forced = (flags & AV_DISPOSITION_FORCED) != 0,
      .hearingImpaired = (flags & AV_DISPOSITION_HEARING_IMPAIRED) != 0,
      .visualImpaired = (flags & AV_DISPOSITION_VISUAL_IMPAIRED) != 0,
  };
}

/** A stream's language, past FFmpeg's "und". */
std::optional<std::string> languageOf(const AVStream& stream) {
  return av::tag(stream.metadata, "language");
}

Container containerOf(const AVFormatContext& context) {
  Container container;
  if (context.iformat != nullptr) {
    container.name = av::name(context.iformat->name);
    container.longName = av::name(context.iformat->long_name);
  }
  // The container's duration and rate are in AV_TIME_BASE and bits/s.
  if (context.duration != AV_NOPTS_VALUE && context.duration > 0) {
    container.duration = std::chrono::microseconds(context.duration);
  }
  container.bitRate = presentPositive(context.bit_rate);
  container.creationTime = av::tag(context.metadata, "creation_time");
  container.timecode = av::tag(context.metadata, "timecode");
  container.brand = av::tag(context.metadata, "major_brand");

  const std::span<AVChapter* const> chapters(context.chapters,
                                             context.nb_chapters);
  for (const AVChapter* chapter : chapters) {
    const auto start = av::time(chapter->start, chapter->time_base);
    if (!start) continue;
    container.chapters.push_back({
        .start = *start,
        .end = av::time(chapter->end, chapter->time_base),
        .title = av::tag(chapter->metadata, "title"),
    });
  }

  const std::span<AVProgram* const> programs(context.programs,
                                             context.nb_programs);
  for (const AVProgram* program : programs) {
    Program named{
        .serviceName = av::tag(program->metadata, "service_name"),
        .serviceProvider = av::tag(program->metadata, "service_provider"),
    };
    if (named.serviceName || named.serviceProvider) {
      container.programs.push_back(std::move(named));
    }
  }
  return container;
}

Tags tagsOf(const AVDictionary* metadata) {
  Tags tags{
      .title = av::tag(metadata, "title"),
      .subtitle = av::tag(metadata, "subtitle"),
      .artist = av::tag(metadata, "artist"),
      .director = av::tag(metadata, "director"),
      .composer = av::tag(metadata, "composer"),
      .albumArtist = av::tag(metadata, "album_artist"),
      .show = av::tag(metadata, "show"),
      .seasonNumber = av::tag(metadata, "season_number"),
      .episodeId = av::tag(metadata, "episode_id"),
      .network = av::tag(metadata, "network"),
      .synopsis = av::tag(metadata, "description"),
      .genre = av::tag(metadata, "genre"),
      .date = av::tag(metadata, "date"),
      .comment = av::tag(metadata, "comment"),
      .copyright = av::tag(metadata, "copyright"),
      .encoder = av::tag(metadata, "encoder"),
  };
  if (!tags.synopsis) tags.synopsis = av::tag(metadata, "synopsis");
  if (!tags.date) tags.date = av::tag(metadata, "year");
  return tags;
}

/** 4:2:0 and the like, for a planar YUV format; none for RGB or gray. */
std::optional<std::string> subsamplingOf(const AVPixFmtDescriptor& format) {
  if ((format.flags & AV_PIX_FMT_FLAG_RGB) != 0 || format.nb_components < 3) {
    return std::nullopt;
  }
  constexpr std::array<std::array<const char*, 3>, 3> kNames = {{
      {"4:4:4", "4:4:0", nullptr},
      {"4:2:2", "4:2:0", nullptr},
      {"4:1:1", nullptr, "4:1:0"},
  }};
  const std::size_t w = format.log2_chroma_w;
  const std::size_t h = format.log2_chroma_h;
  if (w >= kNames.size() || h >= kNames[w].size()) return std::nullopt;
  return av::name(kNames[w][h]);
}

/** The pixel format's name, depth and chroma subsampling. */
void readPixels(const AVCodecParameters& parameters, VideoStream& video) {
  const auto format = static_cast<AVPixelFormat>(parameters.format);
  if (format != AV_PIX_FMT_NONE) {
    video.pixelFormat = av::name(av_get_pix_fmt_name(format));
    if (const AVPixFmtDescriptor* descriptor = av_pix_fmt_desc_get(format)) {
      video.bitDepth = presentPositive(descriptor->comp[0].depth);
      video.chromaSubsampling = subsamplingOf(*descriptor);
    }
  }
  if (!video.bitDepth) {
    video.bitDepth = presentPositive(parameters.bits_per_raw_sample);
  }
}

/** Colour description: each UNSPECIFIED value stays empty. */
void readColor(const AVCodecParameters& parameters, VideoStream& video) {
  if (parameters.chroma_location != AVCHROMA_LOC_UNSPECIFIED) {
    video.chromaLocation =
        av::name(av_chroma_location_name(parameters.chroma_location));
  }
  if (parameters.color_range == AVCOL_RANGE_MPEG) {
    video.colorRange = ColorRange::kLimited;
  } else if (parameters.color_range == AVCOL_RANGE_JPEG) {
    video.colorRange = ColorRange::kFull;
  }
  if (parameters.color_primaries != AVCOL_PRI_UNSPECIFIED) {
    video.colorPrimaries =
        av::name(av_color_primaries_name(parameters.color_primaries));
  }
  if (parameters.color_trc != AVCOL_TRC_UNSPECIFIED) {
    video.transfer = av::name(av_color_transfer_name(parameters.color_trc));
  }
  if (parameters.color_space != AVCOL_SPC_UNSPECIFIED) {
    video.colorMatrix = av::name(av_color_space_name(parameters.color_space));
  }
}

/** HDR10's static metadata and Dolby Vision, from the coded side data. */
Hdr hdrOf(const AVStream& stream, const AVCodecParameters& parameters) {
  Hdr hdr;
  if (const AVPacketSideData* side =
          av::sideData(stream, AV_PKT_DATA_MASTERING_DISPLAY_METADATA)) {
    // FFmpeg's side data is a byte buffer holding the struct it names.
    const auto& meta =
        *std::bit_cast<const AVMasteringDisplayMetadata*>(side->data);
    MasteringDisplay display;
    if (meta.has_primaries != 0) {
      std::array<std::array<double, 2>, 3> primaries{};
      for (std::size_t i = 0; i < primaries.size(); ++i) {
        primaries.at(i) = {av_q2d(meta.display_primaries[i][0]),
                           av_q2d(meta.display_primaries[i][1])};
      }
      display.primaries = primaries;
      display.whitePoint = {
          {av_q2d(meta.white_point[0]), av_q2d(meta.white_point[1])}};
    }
    if (meta.has_luminance != 0) {
      display.minLuminance = real(meta.min_luminance);
      display.maxLuminance = presentPositive(av_q2d(meta.max_luminance));
    }
    if (display.primaries || display.minLuminance || display.maxLuminance) {
      hdr.masteringDisplay = display;
    }
  }
  if (const AVPacketSideData* side =
          av::sideData(stream, AV_PKT_DATA_CONTENT_LIGHT_LEVEL)) {
    const auto& light =
        *std::bit_cast<const AVContentLightMetadata*>(side->data);
    hdr.maxCll = presentPositive(static_cast<std::int64_t>(light.MaxCLL));
    hdr.maxFall = presentPositive(static_cast<std::int64_t>(light.MaxFALL));
  }
  if (const AVPacketSideData* side =
          av::sideData(stream, AV_PKT_DATA_DOVI_CONF)) {
    const auto& record =
        *std::bit_cast<const AVDOVIDecoderConfigurationRecord*>(side->data);
    DolbyVision vision{
        .profile = record.dv_profile,
        .level = record.dv_level,
        .rpu = record.rpu_present_flag != 0,
        .enhancement = record.el_present_flag != 0,
        .baseLayer = record.bl_present_flag != 0,
        .compatibility = std::nullopt,
    };
    if (record.bl_present_flag != 0) {
      vision.compatibility = record.dv_bl_signal_compatibility_id;
    }
    hdr.dolbyVision = vision;
  }
  if (hdr.dolbyVision) {
    hdr.format = HdrFormat::kDolbyVision;
  } else if (parameters.color_trc == AVCOL_TRC_SMPTE2084) {
    hdr.format = HdrFormat::kHdr10;
  } else if (parameters.color_trc == AVCOL_TRC_ARIB_STD_B67) {
    hdr.format = HdrFormat::kHlg;
  }
  return hdr;
}

/** The display matrix's rotation, clockwise in [0, 360). */
std::optional<double> rotationOf(const AVStream& stream) {
  const AVPacketSideData* side =
      av::sideData(stream, AV_PKT_DATA_DISPLAYMATRIX);
  if (side == nullptr || side->size < 9 * sizeof(std::int32_t)) {
    return std::nullopt;
  }
  // The side data is FFmpeg's 3×3 int32 matrix, as bytes.
  const double counterClockwise =
      av_display_rotation_get(std::bit_cast<const std::int32_t*>(side->data));
  if (!std::isfinite(counterClockwise)) return std::nullopt;
  double clockwise = std::fmod(-counterClockwise, 360.0);
  if (clockwise < 0) clockwise += 360.0;
  // -0.0 and 360 are both a picture shown as stored.
  if (clockwise == 0.0 || clockwise == 360.0) clockwise = 0.0;
  return clockwise;
}

VideoStream videoOf(const av::Input& input, const AVStream& stream) {
  const AVCodecParameters& parameters = *stream.codecpar;
  VideoStream video;
  video.codec = av::codecName(parameters);
  video.codecTag = av::fourcc(parameters.codec_tag);
  video.profile = av::profileName(parameters);
  if (parameters.level != AV_LEVEL_UNKNOWN && parameters.level > 0) {
    video.level = parameters.level;
  }
  video.width = presentPositive(static_cast<std::int64_t>(parameters.width));
  video.height = presentPositive(static_cast<std::int64_t>(parameters.height));
  video.sampleAspect = av::fraction(input.sampleAspect(stream));
  if (video.width && video.height) {
    const Fraction pixels = video.sampleAspect.value_or(Fraction{});
    const std::int64_t num = *video.width * pixels.num;
    const std::int64_t den = *video.height * pixels.den;
    const std::int64_t divisor = std::gcd(num, den);
    if (divisor > 0) {
      video.displayAspect = presentFraction(num / divisor, den / divisor);
    }
  }
  video.frameRate = av::fraction(input.frameRate(stream));
  const auto averageRate = av::fraction(stream.avg_frame_rate);
  const auto realRate = av::fraction(stream.r_frame_rate);
  if (averageRate && realRate &&
      std::abs(averageRate->value() - realRate->value()) >
          0.01 * realRate->value()) {
    video.variableFrameRate = true;
  }
  video.frameCount = presentPositive(stream.nb_frames);
  switch (parameters.field_order) {
    case AV_FIELD_PROGRESSIVE:
      video.scanType = ScanType::kProgressive;
      break;
    case AV_FIELD_TT:
    case AV_FIELD_TB:
      video.scanType = ScanType::kInterlacedTopFirst;
      break;
    case AV_FIELD_BB:
    case AV_FIELD_BT:
      video.scanType = ScanType::kInterlacedBottomFirst;
      break;
    case AV_FIELD_UNKNOWN:
      break;
  }
  video.bitRate = av::bitRate(stream);
  video.rotation = rotationOf(stream);
  if (const AVPacketSideData* side =
          av::sideData(stream, AV_PKT_DATA_STEREO3D)) {
    const auto& stereo = *std::bit_cast<const AVStereo3D*>(side->data);
    if (stereo.type != AV_STEREO3D_2D) {
      video.stereo3d = av::name(av_stereo3d_type_name(stereo.type));
    }
  }
  if (const AVPacketSideData* side =
          av::sideData(stream, AV_PKT_DATA_SPHERICAL)) {
    const auto& mapping = *std::bit_cast<const AVSphericalMapping*>(side->data);
    video.spherical =
        av::name(av_spherical_projection_name(mapping.projection));
  }
  if (const AVPacketSideData* side =
          av::sideData(stream, AV_PKT_DATA_ICC_PROFILE)) {
    video.iccProfileSize =
        presentPositive(static_cast<std::int64_t>(side->size));
  }
  readPixels(parameters, video);
  readColor(parameters, video);
  video.hdr = hdrOf(stream, parameters);
  return video;
}

AudioTrack audioOf(const AVStream& stream) {
  const AVCodecParameters& parameters = *stream.codecpar;
  AudioTrack track{
      .index = stream.index,
      .codec = av::codecName(parameters),
      .profile = av::profileName(parameters),
      .language = languageOf(stream),
      .title = av::tag(stream.metadata, "title"),
      .channels = std::nullopt,
      .sampleRate =
          presentPositive(static_cast<std::int64_t>(parameters.sample_rate)),
      .bitRate = av::bitRate(stream),
      .disposition = dispositionOf(stream),
  };
  if (parameters.ch_layout.nb_channels > 0) {
    std::array<char, 64> layout{};
    if (av_channel_layout_describe(&parameters.ch_layout, layout.data(),
                                   layout.size()) > 0) {
      track.channels = av::name(layout.data());
    }
  }
  return track;
}

}  // namespace

std::optional<VideoInfoData> probe(std::string_view location,
                                   const ProbeOptions& options) {
  const av::Input input(location, options);
  if (!input.open()) return std::nullopt;
  const AVFormatContext& context = input.context();

  VideoInfoData info;
  info.container = containerOf(context);
  info.tags = tagsOf(context.metadata);
  const AVStream* main = input.best(AVMEDIA_TYPE_VIDEO);
  if (main != nullptr) info.video = videoOf(input, *main);

  for (const AVStream* stream : input.streams()) {
    const AVCodecParameters& parameters = *stream->codecpar;
    if (av::sideData(*stream, AV_PKT_DATA_ENCRYPTION_INIT_INFO) != nullptr) {
      info.container.encrypted = true;
    }
    switch (parameters.codec_type) {
      case AVMEDIA_TYPE_VIDEO:
        if ((stream->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0 &&
            !info.cover) {
          info.cover = Cover{
              .codec = av::codecName(parameters),
              .width =
                  presentPositive(static_cast<std::int64_t>(parameters.width)),
              .height =
                  presentPositive(static_cast<std::int64_t>(parameters.height)),
          };
        }
        break;
      case AVMEDIA_TYPE_AUDIO:
        info.audio.push_back(audioOf(*stream));
        break;
      case AVMEDIA_TYPE_SUBTITLE:
        info.subtitles.push_back({
            .index = stream->index,
            .codec = av::codecName(parameters),
            .language = languageOf(*stream),
            .title = av::tag(stream->metadata, "title"),
            .disposition = dispositionOf(*stream),
        });
        break;
      case AVMEDIA_TYPE_DATA:
        info.data.push_back({
            .index = stream->index,
            .codecTag = av::fourcc(parameters.codec_tag),
            .handler = av::tag(stream->metadata, "handler_name"),
        });
        break;
      case AVMEDIA_TYPE_ATTACHMENT:
        info.container.attachments.push_back({
            .fileName = av::tag(stream->metadata, "filename"),
            .mimeType = av::tag(stream->metadata, "mimetype"),
            .size = presentPositive(
                static_cast<std::int64_t>(parameters.extradata_size)),
        });
        break;
      default:
        break;
    }
  }
  return info;
}

}  // namespace stl::fileinfo::video

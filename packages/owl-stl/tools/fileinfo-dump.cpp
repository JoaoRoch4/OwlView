// SPDX-License-Identifier: BSD-3-Clause

// owl-fileinfo-dump <file or URL>...: prints what owl-stl::fileinfo's
// readers find, one "section.field: value" line per field that is set and
// nothing for a field that is not, which is exactly what a window draws.
// Built with OWL_STL_FILEINFO_TOOLS, to check the readers on real files.

#include <stl/fileinfo/libraries.h>
#include <stl/fileinfo/video/videoinfo.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fi = stl::fileinfo;
namespace video = stl::fileinfo::video;

/** One line for a field, when it is set. */
void field(std::string_view name, const std::optional<std::string>& value) {
  if (value) std::println("  {}: {}", name, *value);
}
void field(std::string_view name, const std::optional<std::int64_t>& value) {
  if (value) std::println("  {}: {}", name, *value);
}
void field(std::string_view name, const std::optional<int>& value) {
  if (value) std::println("  {}: {}", name, *value);
}
void field(std::string_view name, const std::optional<double>& value) {
  if (value) std::println("  {}: {}", name, *value);
}
void field(std::string_view name, const std::optional<bool>& value) {
  if (value) std::println("  {}: {}", name, *value ? "yes" : "no");
}
void field(std::string_view name, const std::optional<fi::Fraction>& value) {
  if (value) {
    std::println("  {}: {}/{} ({:.3f})", name, value->num, value->den,
                 value->value());
  }
}
void field(std::string_view name,
           const std::optional<std::chrono::microseconds>& value) {
  if (value) {
    std::println("  {}: {:.3f} s", name,
                 std::chrono::duration<double>(*value).count());
  }
}

/** A disposition's set flags, comma separated; nothing when none is. */
std::string flags(const video::Disposition& d) {
  std::string text;
  const auto add = [&text](bool on, std::string_view name) {
    if (!on) return;
    if (!text.empty()) text += ", ";
    text += name;
  };
  add(d.isDefault, "default");
  add(d.dub, "dub");
  add(d.original, "original");
  add(d.comment, "comment");
  add(d.forced, "forced");
  add(d.hearingImpaired, "hearing impaired");
  add(d.visualImpaired, "visual impaired");
  return text;
}

void dumpVideo(const video::VideoInfoData& info) {
  const video::Container& c = info.container;
  std::println("[container]");
  field("name", c.name);
  field("longName", c.longName);
  field("duration", c.duration);
  field("bitRate", c.bitRate);
  field("creationTime", c.creationTime);
  field("timecode", c.timecode);
  field("encrypted", c.encrypted);
  for (const video::Chapter& chapter : c.chapters) {
    std::println("  chapter: {:.3f} s{}",
                 std::chrono::duration<double>(chapter.start).count(),
                 chapter.title ? " " + *chapter.title : std::string());
  }
  for (const video::Attachment& a : c.attachments) {
    std::println("  attachment: {} {} {}", a.fileName.value_or("?"),
                 a.mimeType.value_or("?"), a.size.value_or(0));
  }
  for (const video::Program& p : c.programs) {
    std::println("  program: {} / {}", p.serviceName.value_or("?"),
                 p.serviceProvider.value_or("?"));
  }

  const video::Tags& t = info.tags;
  std::println("[tags]");
  field("title", t.title);
  field("subtitle", t.subtitle);
  field("artist", t.artist);
  field("director", t.director);
  field("composer", t.composer);
  field("albumArtist", t.albumArtist);
  field("show", t.show);
  field("seasonNumber", t.seasonNumber);
  field("episodeId", t.episodeId);
  field("network", t.network);
  field("synopsis", t.synopsis);
  field("genre", t.genre);
  field("date", t.date);
  field("comment", t.comment);
  field("copyright", t.copyright);
  field("encoder", t.encoder);

  if (info.video) {
    const video::VideoStream& v = *info.video;
    std::println("[video]");
    field("codec", v.codec);
    field("codecTag", v.codecTag);
    field("profile", v.profile);
    field("level", v.level);
    field("width", v.width);
    field("height", v.height);
    field("sampleAspect", v.sampleAspect);
    field("displayAspect", v.displayAspect);
    field("frameRate", v.frameRate);
    field("variableFrameRate", v.variableFrameRate);
    field("frameCount", v.frameCount);
    if (v.scanType) {
      std::println("  scanType: {}",
                   *v.scanType == video::ScanType::kProgressive ? "progressive"
                   : *v.scanType == video::ScanType::kInterlacedTopFirst
                       ? "interlaced, top first"
                       : "interlaced, bottom first");
    }
    field("bitRate", v.bitRate);
    field("rotation", v.rotation);
    field("stereo3d", v.stereo3d);
    field("spherical", v.spherical);
    field("pixelFormat", v.pixelFormat);
    field("bitDepth", v.bitDepth);
    field("chromaSubsampling", v.chromaSubsampling);
    field("chromaLocation", v.chromaLocation);
    if (v.colorRange) {
      std::println(
          "  colorRange: {}",
          *v.colorRange == video::ColorRange::kLimited ? "limited" : "full");
    }
    field("colorPrimaries", v.colorPrimaries);
    field("transfer", v.transfer);
    field("colorMatrix", v.colorMatrix);
    field("iccProfileSize", v.iccProfileSize);
    const video::Hdr& h = v.hdr;
    if (h.format) {
      std::println("  hdr: {}", *h.format == video::HdrFormat::kHdr10 ? "HDR10"
                                : *h.format == video::HdrFormat::kHlg
                                    ? "HLG"
                                    : "Dolby Vision");
    }
    if (h.masteringDisplay) {
      field("masteringMinNits", h.masteringDisplay->minLuminance);
      field("masteringMaxNits", h.masteringDisplay->maxLuminance);
      if (h.masteringDisplay->primaries)
        std::println("  masteringPrimaries: yes");
    }
    field("maxCll", h.maxCll);
    field("maxFall", h.maxFall);
    if (h.dolbyVision) {
      std::println("  dolbyVision: profile {} level {}", h.dolbyVision->profile,
                   h.dolbyVision->level);
    }
  }
  if (info.cover) {
    std::println("[cover]");
    field("codec", info.cover->codec);
    field("width", info.cover->width);
    field("height", info.cover->height);
  }
  for (const video::AudioTrack& a : info.audio) {
    std::println("[audio #{}]", a.index);
    field("codec", a.codec);
    field("profile", a.profile);
    field("language", a.language);
    field("title", a.title);
    field("channels", a.channels);
    field("sampleRate", a.sampleRate);
    field("bitRate", a.bitRate);
    if (a.disposition.any()) std::println("  flags: {}", flags(a.disposition));
  }
  for (const video::SubtitleTrack& s : info.subtitles) {
    std::println("[subtitle #{}]", s.index);
    field("codec", s.codec);
    field("language", s.language);
    field("title", s.title);
    if (s.disposition.any()) std::println("  flags: {}", flags(s.disposition));
  }
  for (const video::DataTrack& d : info.data) {
    std::println("[data #{}]", d.index);
    field("codecTag", d.codecTag);
    field("handler", d.handler);
  }
}

}  // namespace

int main(int argc, char** argv) {
  const fi::Libraries on = fi::enabledLibraries();
  std::println("libraries: ffmpeg={} taglib={} exiv2={}", on.ffmpeg, on.taglib,
               on.exiv2);
  // argv is the C runtime's array: read as a span of its own length.
  const std::span<char*> args(argv, static_cast<std::size_t>(argc));
  int failed = 0;
  for (const char* location : args.subspan(1)) {
    std::println("== {}", location);
    const std::optional<video::VideoInfoData> info = video::probe(location);
    if (!info) {
      std::println("  (FFmpeg could not open it)");
      ++failed;
      continue;
    }
    dumpVideo(*info);
  }
  return failed == 0 ? 0 : 1;
}

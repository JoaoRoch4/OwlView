// SPDX-License-Identifier: BSD-3-Clause

#include "stl/fileinfo/classify.h"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

#include "stl/fileinfo/source.h"

#if OWL_STL_EXIV2
#include <exiv2/error.hpp>
#include <exiv2/image.hpp>
#endif

namespace stl::fileinfo {

namespace {

/** FFmpeg's demuxers of pictures, still or animated, by their name. */
constexpr std::array<std::string_view, 5> kPictureDemuxers{
    "image2", "gif", "apng", "webp", "jpegxl_anim"};

/**
 * FFmpeg's demuxers of text art: ANSI (tty, which claims .txt) and binary
 * text (bin, xbin, adf, idf, which claim .bin). With no other format to
 * take a file, FFmpeg settles for one of them at the end of its probe, and
 * any text file gets a 640x400 "video": to a person it is a plain file.
 */
constexpr std::array<std::string_view, 5> kTextArtDemuxers{"tty", "bin", "xbin",
                                                           "adf", "idf"};

/**
 * The ISO BMFF brands of a picture (ISO/IEC 23008-12, the AV1 image
 * format): HEIF and HEIC still images and sequences, AVIF and its
 * sequence, and Canon's CR3 ("crx ", trimmed). A video's MP4 says isom,
 * mp42 or qt instead, an audio's M4A.
 */
constexpr std::array<std::string_view, 9> kPictureBrands{
    "mif1", "msf1", "heic", "heix", "heim", "heis", "avif", "avis", "crx"};

#if OWL_STL_EXIV2
/**
 * Whether an Exiv2 image type is a picture. Its video types (QuickTime,
 * RIFF, Matroska, ASF, only built with EXV_ENABLE_VIDEO) are not, nor its
 * own metadata file (exv) and an XMP sidecar, which are text beside a
 * picture. Nor is bmff by itself: Exiv2 0.28's isBmffType() takes every
 * file that starts with an ftyp box, so every MP4, MOV and M4A too; the
 * container's brand, which FFmpeg reads, decides (isPictureContainer()).
 * Any other type, a new one too, is a picture.
 */
constexpr bool isPictureType(Exiv2::ImageType type) {
  switch (type) {
    case Exiv2::ImageType::none:
    case Exiv2::ImageType::bmff:
    case Exiv2::ImageType::exv:
    case Exiv2::ImageType::xmp:
    case Exiv2::ImageType::qtime:
    case Exiv2::ImageType::riff:
    case Exiv2::ImageType::mkv:
    case Exiv2::ImageType::asf:
      return false;
    default:
      return true;
  }
}
#endif

}  // namespace

/**
 * FFmpeg names a demuxer that reads several formats with all of them
 * ("mov,mp4,m4a,3gp,3g2,mj2"), and each image format's pipe demuxer is
 * `<format>_pipe` (png_pipe, jpeg_pipe, webp_pipe). A picture in an ISO BMFF
 * box (HEIC, AVIF) opens with the mov demuxer, as an MP4 does: only its
 * major brand tells them apart.
 */
bool isPictureContainer(const video::Container& container) {
  if (container.name) {
    const std::string_view name = *container.name;
    if (std::ranges::contains(kPictureDemuxers, name)) return true;
    if (name.ends_with("_pipe")) return true;
  }
  return container.brand &&
         std::ranges::contains(kPictureBrands,
                               std::string_view(*container.brand));
}

/**
 * The order is what each library knows best: Exiv2 knows pictures FFmpeg
 * can't open (a RAW); FFmpeg's text art is no media; its container says a
 * GIF or a HEIC is a picture
 * though it has a video stream; then the streams decide. A cover is no
 * video stream: the probe keeps it apart (VideoInfoData::cover).
 */
Kind kindOf(const std::optional<video::VideoInfoData>& probed, bool picture) {
  if (picture) return Kind::kImage;
  if (!probed) return Kind::kFile;
  if (probed->container.name &&
      std::ranges::contains(kTextArtDemuxers,
                            std::string_view(*probed->container.name))) {
    return Kind::kFile;
  }
  if (isPictureContainer(probed->container)) return Kind::kImage;
  if (probed->video) return Kind::kVideo;
  if (!probed->audio.empty()) return Kind::kAudio;
  return Kind::kFile;
}

/**
 * Exiv2 reads only the first bytes for this: cheap enough to run when Info
 * opens. Its getType() returns none for a file it can't open; an
 * Exiv2::Error from a file it chokes on means no picture, and never leaves
 * here (the prompt: a corrupt file must not bring the window down).
 */
bool isPicture(std::string_view location) {
#if OWL_STL_EXIV2
  if (isUrl(location)) return false;
  try {
    return isPictureType(Exiv2::ImageFactory::getType(std::string(location)));
  } catch (const Exiv2::Error&) {
    return false;
  }
#else
  static_cast<void>(location);
  return false;
#endif
}

Kind classify(std::string_view location,
              const std::optional<video::VideoInfoData>& probed) {
  return kindOf(probed, isPicture(location));
}

}  // namespace stl::fileinfo

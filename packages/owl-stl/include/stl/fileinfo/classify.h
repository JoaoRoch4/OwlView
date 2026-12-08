// SPDX-License-Identifier: BSD-3-Clause

// What a file is, by what it holds rather than by its extension (the
// user's prompt, Phase 2: "classificação pelo conteúdo, não só pela
// extensão"): a picture, a video, an audio, or a plain file. Which window
// model shows it follows from this.

#ifndef STL_FILEINFO_CLASSIFY_H
#define STL_FILEINFO_CLASSIFY_H

#include <optional>
#include <string_view>

#include "stl/fileinfo/file.h"
#include "stl/fileinfo/video/videoinfo.h"

namespace stl::fileinfo {

/**
 * Whether a probed container is a picture's: an image demuxer of FFmpeg
 * (image2, gif, apng, the *_pipe ones) or an ISO BMFF picture brand (HEIF,
 * HEIC, AVIF, still or a sequence), which FFmpeg opens with the same mov
 * demuxer as an MP4.
 */
[[nodiscard]] bool isPictureContainer(const video::Container& container);

/**
 * The kind, from what FFmpeg read (probed; std::nullopt when it couldn't
 * open the file) and whether Exiv2 took it for a picture (picture). Exiv2
 * comes first: a camera's RAW is no FFmpeg input. Then a picture container
 * is an image, animated too (GIF, APNG, an AVIF sequence); a video stream
 * a video; audio tracks alone an audio, its cover (an attached picture)
 * being no video stream; anything else a plain file.
 */
[[nodiscard]] Kind kindOf(const std::optional<video::VideoInfoData>& probed,
                          bool picture);

/**
 * Whether Exiv2's ImageFactory::getType() reads the file at location as a
 * picture it holds metadata of: JPEG, PNG, GIF, WebP, TIFF, the RAWs and
 * the like, not its video types nor an XMP sidecar. An ISO BMFF file
 * (HEIC, AVIF, CR3, but MP4 too) is left to FFmpeg's brand. false for a
 * URL (Exiv2 reads paths), without Exiv2, or when it can't read the file.
 */
[[nodiscard]] bool isPicture(std::string_view location);

/** kindOf(probed, isPicture(location)). */
[[nodiscard]] Kind classify(std::string_view location,
                            const std::optional<video::VideoInfoData>& probed);

}  // namespace stl::fileinfo

#endif  // STL_FILEINFO_CLASSIFY_H

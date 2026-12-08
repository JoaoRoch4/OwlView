// SPDX-License-Identifier: BSD-3-Clause

// stl::fileinfo::video::probe() when owl-stl::fileinfo is built without
// FFmpeg (OWL_STL_FFMPEG OFF, which the configure warns about): nothing
// is read, so a window shows a video as a file without video fields.

#include "stl/fileinfo/video/videoinfo.h"

namespace stl::fileinfo::video {

std::optional<VideoInfoData> probe(std::string_view /*location*/,
                                   const ProbeOptions& /*options*/) {
  return std::nullopt;
}

}  // namespace stl::fileinfo::video

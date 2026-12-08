// SPDX-License-Identifier: BSD-3-Clause

#ifndef INFOWRITER_H
#define INFOWRITER_H

#include <stl/fileinfo/file.h>
#include <stl/fileinfo/video/videoinfo.h>

#include "infopage.h"

namespace owl::media::info {

// The Qt side of owl-stl::fileinfo's window models: what a model shows
// (stl::fileinfo::FileInfoWindowModel and its subclasses decide which fields
// and sections a file has) worded for the info window, in the app's
// language, with the numbers in its locale. Pure data in, pure data out: no
// file is read here (InfoReader reads them).

/** The page of a file that is not media: the header and the File section. */
[[nodiscard]] InfoPage pageOf(const stl::fileinfo::FileInfoData& file);

/**
 * The page of a video: the header, Video, Color and HDR, Tracks, Details,
 * Container, Comment, Tags and File, each only when the video has one of its
 * fields.
 */
[[nodiscard]] InfoPage pageOf(const stl::fileinfo::FileInfoData& file,
                              const stl::fileinfo::MediaInfoData& media,
                              const stl::fileinfo::video::VideoInfoData& video);

}  // namespace owl::media::info

#endif  // INFOWRITER_H

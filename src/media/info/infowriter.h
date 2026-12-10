// SPDX-License-Identifier: BSD-3-Clause

#ifndef INFOWRITER_H
#define INFOWRITER_H

#include <stl/fileinfo/file.h>
#include <stl/fileinfo/video/videoinfo.h>

#include <QString>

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
/**
 * The page of a file that is no video or audio (a picture, a GIF) and
 * keeps tags: the header, the Tags section and the File section.
 */
[[nodiscard]] InfoPage pageOf(const stl::fileinfo::FileInfoData& file,
                              const stl::fileinfo::MediaInfoData& media);
[[nodiscard]] InfoPage pageOf(const stl::fileinfo::FileInfoData& file,
                              const stl::fileinfo::MediaInfoData& media,
                              const stl::fileinfo::video::VideoInfoData& video);

/**
 * The page as text, for "Copy all": the header's lines (title, subtitle,
 * facts, the chips joined by " · "), then each section's title, its rows as
 * "label: value" and its tags on one line, a blank line between the blocks.
 * Every section is there, closed ones too; an empty page is an empty text.
 */
[[nodiscard]] QString textOf(const InfoPage& page);

}  // namespace owl::media::info

#endif  // INFOWRITER_H

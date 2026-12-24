// SPDX-License-Identifier: BSD-3-Clause

#ifndef INFOWRITER_H
#define INFOWRITER_H

#include <owl/fileinfo/file.h>
#include <owl/fileinfo/image/imageinfo.h>
#include <owl/fileinfo/video/videoinfo.h>

#include <QString>

#include "infopage.h"

namespace owl::media::info {

// The Qt side of owl::fileinfo's window models: what a model shows
// (owl::fileinfo::FileInfoWindowModel and its subclasses decide which fields
// and sections a file has) worded for the info window, in the app's
// language, with the numbers in its locale. Pure data in, pure data out: no
// file is read here (InfoReader reads them).

/** The page of a file that is not media: the header and the File section. */
[[nodiscard]] InfoPage pageOf(const owl::fileinfo::FileInfoData& file);

/**
 * The page of a video: the header, Video, Color and HDR, Tracks, Details,
 * Container, Camera, Place, Comment, Tags, All metadata and File, each only
 * when the video, or its shot (video::shotOf()), has one of its fields.
 */
/**
 * The page of a file that is no video or audio (a picture, a GIF) and
 * keeps tags: the header, the Tags section and the File section.
 */
[[nodiscard]] InfoPage pageOf(const owl::fileinfo::FileInfoData& file,
                              const owl::fileinfo::MediaInfoData& media);
[[nodiscard]] InfoPage pageOf(
    const owl::fileinfo::FileInfoData& file,
    const owl::fileinfo::MediaInfoData& media,
    const owl::fileinfo::video::VideoInfoData& video,
    const owl::fileinfo::image::ImageInfoData& shot = {});
/**
 * The page of a picture: the header, Picture, Camera, Place, Comment, Tags,
 * All metadata (what else Exiv2 read, folded) and File.
 */
[[nodiscard]] InfoPage pageOf(
    const owl::fileinfo::FileInfoData& file,
    const owl::fileinfo::MediaInfoData& media,
    const owl::fileinfo::image::ImageInfoData& picture);

/**
 * The page as text, for "Copy all": the header's lines (title, subtitle,
 * facts, the chips joined by " · "), then each section's title, its rows as
 * "label: value" and its tags on one line, a blank line between the blocks.
 * Every section is there, closed ones too; an empty page is an empty text.
 */
[[nodiscard]] QString textOf(const InfoPage& page);

}  // namespace owl::media::info

#endif  // INFOWRITER_H

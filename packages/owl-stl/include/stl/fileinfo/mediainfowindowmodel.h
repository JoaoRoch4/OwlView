// SPDX-License-Identifier: BSD-3-Clause

#ifndef STL_FILEINFO_MEDIAINFOWINDOWMODEL_H
#define STL_FILEINFO_MEDIAINFOWINDOWMODEL_H

#include "stl/fileinfo/fileinfowindowmodel.h"

namespace stl::fileinfo {

/**
 * The info window of media (images, videos, audio): what every kind can
 * carry, the comment and the tags, over FileInfoWindowModel. For video and
 * audio, Exiv2 can read XMP from a sidecar file (name.xmp), which is where
 * rating, label and tags usually live for them.
 */
class MediaInfoWindowModel : public FileInfoWindowModel {
 public:
  MediaInfoWindowModel(FileInfoData file, MediaInfoData media);

  /** The media's title tag, else the file's name. */
  void ShowTitle() override;
  void ShowSubTitle() override;

  // The dates are every file's: FileInfoWindowModel's File section.

  // Shared metadata: every media type can carry it.
  virtual void ShowCopyright();    // Exif.Image.Copyright / Xmp.dc.rights /
                                   // TagLib "COPYRIGHT" / ffmpeg "copyright"
  virtual void ShowRating();       // Xmp.xmp.Rating / Exif.Image.Rating /
                                   // ID3v2 POPM rating() (0..255)
  virtual void ShowColorLabel();   // Xmp.xmp.Label: red, green...
  virtual void ShowCreatorTool();  // Exif.Image.Software / Xmp.xmp.CreatorTool
                                   // / ffmpeg "encoder" / TagLib "ENCODING"

  [[nodiscard]] virtual bool HasComment() const;
  [[nodiscard]] virtual bool HasTags() const;

  virtual void ShowComment();
  virtual void ShowTagsSubMenu();

  // Non-virtual on purpose: fixed flow for every media type (Template
  // Method).
  void ShowCommentIfHave();
  void ShowTagsSubMenuIfHave();

 protected:
  [[nodiscard]] const MediaInfoData& media() const { return media_; }

 private:
  MediaInfoData media_;
};

}  // namespace stl::fileinfo

#endif  // STL_FILEINFO_MEDIAINFOWINDOWMODEL_H

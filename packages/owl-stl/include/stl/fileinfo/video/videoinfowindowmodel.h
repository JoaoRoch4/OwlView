// SPDX-License-Identifier: BSD-3-Clause

#ifndef STL_FILEINFO_VIDEO_VIDEOINFOWINDOWMODEL_H
#define STL_FILEINFO_VIDEO_VIDEOINFOWINDOWMODEL_H

#include "stl/fileinfo/mediainfowindowmodel.h"
#include "stl/fileinfo/video/videoinfo.h"

namespace stl::fileinfo::video {

/**
 * The info window of a video file (the user's interface, 2026-12-08), on
 * what probe() read: FFmpeg's container, streams and side data. TagLib's
 * MP4 tags and Exiv2's XMP sidecar come in through MediaInfoData.
 */
class VideoInfoWindowModel : public MediaInfoWindowModel {
 public:
  VideoInfoWindowModel(FileInfoData file, MediaInfoData media,
                       VideoInfoData video);

  /**
   * The header, then Video, Colour and HDR, Tracks, Movie, Container,
   * the comment, the tags and File: each only when it has a field.
   */
  int Show() override;
  void ShowSubTitle() override;
  [[nodiscard]] Kind kind() const override { return Kind::kVideo; }

  // Container (AVFormatContext)
  virtual void ShowContainerType();   // iformat->name / long_name
  virtual void ShowDuration();        // duration, in AV_TIME_BASE
  virtual void ShowOverallBitRate();  // bit_rate
  virtual void ShowCreationTime();    // metadata "creation_time"
  virtual void ShowChapters();        // chapters + their metadata "title"
  virtual void ShowAttachments();     // AVMEDIA_TYPE_ATTACHMENT
  virtual void ShowPrograms();        // programs: "service_name"...
  virtual void ShowEncryption();      // ENCRYPTION_INIT_INFO side data
  virtual void ShowTimecode();        // metadata "timecode"

  // Movie and series tags (ffmpeg metadata; TagLib MP4 for mp4/m4v)
  virtual void ShowCredits();      // "artist", "director", "composer"...
  virtual void ShowSeriesInfo();   // "show", "season_number", "episode_id"...
  virtual void ShowSynopsis();     // "description" / "synopsis"
  virtual void ShowGenre();        // "genre"
  virtual void ShowReleaseDate();  // "date"
  virtual void ShowCoverArt();     // AV_DISPOSITION_ATTACHED_PIC

  // Video stream (AVCodecParameters)
  virtual void ShowVideoCodec();    // avcodec_get_name(): h264, hevc, av1...
  virtual void ShowCodecTag();      // av_fourcc_make_string(codec_tag)
  virtual void ShowCodecProfile();  // avcodec_profile_name(): High, Main 10
  virtual void ShowCodecLevel();    // level: 41 = 4.1
  virtual void ShowResolution();    // width x height
  virtual void ShowAspectRatio();   // av_guess_sample_aspect_ratio()
  virtual void ShowFrameRate();     // av_guess_frame_rate(); VFR hint
  virtual void ShowFrameCount();    // stream->nb_frames
  virtual void ShowScanType();      // field_order
  virtual void ShowVideoBitRate();  // bit_rate (mkv: metadata "BPS")
  virtual void ShowRotation();      // DISPLAYMATRIX
  virtual void ShowStereo3D();      // STEREO3D
  virtual void ShowSpherical();     // SPHERICAL

  // Pixel format and color
  virtual void ShowPixelFormat();        // av_get_pix_fmt_name()
  virtual void ShowBitDepth();           // comp[0].depth
  virtual void ShowChromaSubsampling();  // log2_chroma_w/h
  virtual void ShowChromaLocation();     // av_chroma_location_name()
  virtual void ShowColorRange();         // color_range
  virtual void ShowColorPrimaries();     // color_primaries
  virtual void ShowTransfer();           // color_trc
  virtual void ShowColorMatrix();        // color_space
  virtual void ShowIccProfile();         // ICC_PROFILE side data

  // HDR (codecpar->coded_side_data)
  virtual void ShowHdrFormat();          // PQ = HDR10, HLG, DOVI_CONF
  virtual void ShowMasteringDisplay();   // MASTERING_DISPLAY_METADATA
  virtual void ShowContentLightLevel();  // CONTENT_LIGHT_LEVEL
  virtual void ShowDolbyVision();        // DOVI_CONF

  // Other tracks
  virtual void ShowAudioTracks();
  virtual void ShowSubtitleTracks();
  virtual void ShowDataTracks();

  [[nodiscard]] virtual bool HasVideoSection() const;
  [[nodiscard]] virtual bool HasColorSection() const;
  [[nodiscard]] virtual bool HasTracksSection() const;
  [[nodiscard]] virtual bool HasMovieSection() const;
  [[nodiscard]] virtual bool HasContainerSection() const;

  void ShowVideoSectionIfHave();
  void ShowColorSectionIfHave();
  void ShowTracksSectionIfHave();
  void ShowMovieSectionIfHave();
  void ShowContainerSectionIfHave();

 protected:
  [[nodiscard]] const VideoInfoData& video() const { return video_; }

 private:
  VideoInfoData video_;
};

/**
 * What a video's own tags give every media field: its title and subtitle,
 * copyright, comment and the software that wrote it (FFmpeg's metadata).
 * A sidecar's XMP or the post's tags add to it before the model gets it.
 */
[[nodiscard]] MediaInfoData mediaInfoOf(const VideoInfoData& video);

}  // namespace stl::fileinfo::video

#endif  // STL_FILEINFO_VIDEO_VIDEOINFOWINDOWMODEL_H

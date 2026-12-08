// SPDX-License-Identifier: BSD-3-Clause

#include "stl/fileinfo/video/videoinfowindowmodel.h"

#include <utility>

namespace stl::fileinfo::video {

VideoInfoWindowModel::VideoInfoWindowModel(FileInfoData file,
                                           MediaInfoData media,
                                           VideoInfoData video)
    : MediaInfoWindowModel(std::move(file), std::move(media)),
      video_(std::move(video)) {}

/**
 * The whole window, in the order the prototype shows it: what plays first
 * (the video, its colour, the tracks), then what describes it (the movie's
 * tags, the container, the comment and the tags), the file last.
 */
int VideoInfoWindowModel::Show() {
  resetShown();
  ShowHeader();
  ShowVideoSectionIfHave();
  ShowColorSectionIfHave();
  ShowTracksSectionIfHave();
  ShowMovieSectionIfHave();
  ShowContainerSectionIfHave();
  ShowCommentIfHave();
  ShowTagsSubMenuIfHave();
  ShowFileSectionIfHave();
  return shown();
}

// The subtitle: the media's own, else the series' show.
void VideoInfoWindowModel::ShowSubTitle() {
  if (media().subtitle) {
    MediaInfoWindowModel::ShowSubTitle();
  } else {
    ShowIfSet(Field::kSubTitle, video_.tags.subtitle);
  }
}

// --- Container ---------------------------------------------------------

void VideoInfoWindowModel::ShowContainerType() {
  if (video_.container.longName) {
    ShowValue(Field::kContainerType, *video_.container.longName);
  } else {
    ShowIfSet(Field::kContainerType, video_.container.name);
  }
}

void VideoInfoWindowModel::ShowDuration() {
  ShowIfSet(Field::kDuration, video_.container.duration);
}

void VideoInfoWindowModel::ShowOverallBitRate() {
  ShowIfSet(Field::kOverallBitRate, video_.container.bitRate);
}

void VideoInfoWindowModel::ShowCreationTime() {
  ShowIfSet(Field::kCreationTime, video_.container.creationTime);
}

void VideoInfoWindowModel::ShowChapters() {
  for (const Chapter& chapter : video_.container.chapters) {
    ShowValue(Field::kChapter, &chapter);
  }
}

void VideoInfoWindowModel::ShowAttachments() {
  for (const Attachment& attachment : video_.container.attachments) {
    ShowValue(Field::kAttachment, &attachment);
  }
}

void VideoInfoWindowModel::ShowPrograms() {
  for (const Program& program : video_.container.programs) {
    ShowValue(Field::kProgram, &program);
  }
}

void VideoInfoWindowModel::ShowEncryption() {
  if (video_.container.encrypted.value_or(false)) {
    ShowValue(Field::kEncryption, true);
  }
}

void VideoInfoWindowModel::ShowTimecode() {
  ShowIfSet(Field::kTimecode, video_.container.timecode);
}

// --- Movie and series ----------------------------------------------------

void VideoInfoWindowModel::ShowCredits() {
  const Tags& tags = video_.tags;
  ShowIfSet(Field::kArtist, tags.artist);
  ShowIfSet(Field::kDirector, tags.director);
  ShowIfSet(Field::kComposer, tags.composer);
  ShowIfSet(Field::kAlbumArtist, tags.albumArtist);
}

void VideoInfoWindowModel::ShowSeriesInfo() {
  const Tags& tags = video_.tags;
  ShowIfSet(Field::kShow, tags.show);
  ShowIfSet(Field::kSeason, tags.seasonNumber);
  ShowIfSet(Field::kEpisode, tags.episodeId);
  ShowIfSet(Field::kNetwork, tags.network);
}

void VideoInfoWindowModel::ShowSynopsis() {
  ShowIfSet(Field::kSynopsis, video_.tags.synopsis);
}

void VideoInfoWindowModel::ShowGenre() {
  ShowIfSet(Field::kGenre, video_.tags.genre);
}

void VideoInfoWindowModel::ShowReleaseDate() {
  ShowIfSet(Field::kReleaseDate, video_.tags.date);
}

void VideoInfoWindowModel::ShowCoverArt() {
  if (video_.cover) ShowValue(Field::kCoverArt, &*video_.cover);
}

// --- The video stream ------------------------------------------------------

void VideoInfoWindowModel::ShowVideoCodec() {
  if (video_.video) ShowIfSet(Field::kVideoCodec, video_.video->codec);
}

void VideoInfoWindowModel::ShowCodecTag() {
  if (video_.video) ShowIfSet(Field::kCodecTag, video_.video->codecTag);
}

void VideoInfoWindowModel::ShowCodecProfile() {
  if (video_.video) ShowIfSet(Field::kCodecProfile, video_.video->profile);
}

void VideoInfoWindowModel::ShowCodecLevel() {
  if (video_.video && video_.video->level) {
    ShowValue(Field::kCodecLevel,
              static_cast<std::int64_t>(*video_.video->level));
  }
}

void VideoInfoWindowModel::ShowResolution() {
  if (video_.video && video_.video->width && video_.video->height) {
    ShowValue(Field::kResolution, Dimensions{.width = *video_.video->width,
                                             .height = *video_.video->height});
  }
}

void VideoInfoWindowModel::ShowAspectRatio() {
  if (video_.video) ShowIfSet(Field::kAspectRatio, video_.video->displayAspect);
}

void VideoInfoWindowModel::ShowFrameRate() {
  if (!video_.video) return;
  ShowIfSet(Field::kFrameRate, video_.video->frameRate);
  ShowIfSet(Field::kVariableFrameRate, video_.video->variableFrameRate);
}

void VideoInfoWindowModel::ShowFrameCount() {
  if (video_.video) ShowIfSet(Field::kFrameCount, video_.video->frameCount);
}

void VideoInfoWindowModel::ShowScanType() {
  if (video_.video) ShowIfSet(Field::kScanType, video_.video->scanType);
}

void VideoInfoWindowModel::ShowVideoBitRate() {
  if (video_.video) ShowIfSet(Field::kVideoBitRate, video_.video->bitRate);
}

void VideoInfoWindowModel::ShowRotation() {
  // A matrix that turns nothing is a picture shown as stored.
  if (video_.video && video_.video->rotation.value_or(0.0) != 0.0) {
    ShowValue(Field::kRotation, *video_.video->rotation);
  }
}

void VideoInfoWindowModel::ShowStereo3D() {
  if (video_.video) ShowIfSet(Field::kStereo3D, video_.video->stereo3d);
}

void VideoInfoWindowModel::ShowSpherical() {
  if (video_.video) ShowIfSet(Field::kSpherical, video_.video->spherical);
}

// --- Pixels, colour and HDR ------------------------------------------------

void VideoInfoWindowModel::ShowPixelFormat() {
  if (video_.video) ShowIfSet(Field::kPixelFormat, video_.video->pixelFormat);
}

void VideoInfoWindowModel::ShowBitDepth() {
  if (video_.video && video_.video->bitDepth) {
    ShowValue(Field::kBitDepth,
              static_cast<std::int64_t>(*video_.video->bitDepth));
  }
}

void VideoInfoWindowModel::ShowChromaSubsampling() {
  if (video_.video) {
    ShowIfSet(Field::kChromaSubsampling, video_.video->chromaSubsampling);
  }
}

void VideoInfoWindowModel::ShowChromaLocation() {
  if (video_.video) {
    ShowIfSet(Field::kChromaLocation, video_.video->chromaLocation);
  }
}

void VideoInfoWindowModel::ShowColorRange() {
  if (video_.video) ShowIfSet(Field::kColorRange, video_.video->colorRange);
}

void VideoInfoWindowModel::ShowColorPrimaries() {
  if (video_.video) {
    ShowIfSet(Field::kColorPrimaries, video_.video->colorPrimaries);
  }
}

void VideoInfoWindowModel::ShowTransfer() {
  if (video_.video) ShowIfSet(Field::kTransfer, video_.video->transfer);
}

void VideoInfoWindowModel::ShowColorMatrix() {
  if (video_.video) ShowIfSet(Field::kColorMatrix, video_.video->colorMatrix);
}

void VideoInfoWindowModel::ShowIccProfile() {
  if (video_.video) ShowIfSet(Field::kIccProfile, video_.video->iccProfileSize);
}

void VideoInfoWindowModel::ShowHdrFormat() {
  if (video_.video) ShowIfSet(Field::kHdrFormat, video_.video->hdr.format);
}

void VideoInfoWindowModel::ShowMasteringDisplay() {
  if (video_.video && video_.video->hdr.masteringDisplay) {
    ShowValue(Field::kMasteringDisplay, &*video_.video->hdr.masteringDisplay);
  }
}

void VideoInfoWindowModel::ShowContentLightLevel() {
  if (!video_.video) return;
  ShowIfSet(Field::kMaxCll, video_.video->hdr.maxCll);
  ShowIfSet(Field::kMaxFall, video_.video->hdr.maxFall);
}

void VideoInfoWindowModel::ShowDolbyVision() {
  if (video_.video && video_.video->hdr.dolbyVision) {
    ShowValue(Field::kDolbyVision, &*video_.video->hdr.dolbyVision);
  }
}

// --- Other tracks ----------------------------------------------------------

void VideoInfoWindowModel::ShowAudioTracks() {
  for (const AudioTrack& track : video_.audio) {
    ShowValue(Field::kAudioTrack, &track);
  }
}

void VideoInfoWindowModel::ShowSubtitleTracks() {
  for (const SubtitleTrack& track : video_.subtitles) {
    ShowValue(Field::kSubtitleTrack, &track);
  }
}

void VideoInfoWindowModel::ShowDataTracks() {
  for (const DataTrack& track : video_.data) {
    ShowValue(Field::kDataTrack, &track);
  }
}

// --- Sections: each opens only when one of its fields is there -------------

bool VideoInfoWindowModel::HasVideoSection() const {
  if (!video_.video) return false;
  const VideoStream& v = *video_.video;
  return v.codec || v.codecTag || v.profile || v.level || v.width ||
         v.displayAspect || v.frameRate || v.frameCount || v.scanType ||
         v.bitRate || v.rotation.value_or(0.0) != 0.0 || v.stereo3d ||
         v.spherical;
}

bool VideoInfoWindowModel::HasColorSection() const {
  if (!video_.video) return false;
  const VideoStream& v = *video_.video;
  return v.pixelFormat || v.bitDepth || v.chromaSubsampling ||
         v.chromaLocation || v.colorRange || v.colorPrimaries || v.transfer ||
         v.colorMatrix || v.iccProfileSize || v.hdr.format ||
         v.hdr.masteringDisplay || v.hdr.maxCll || v.hdr.maxFall ||
         v.hdr.dolbyVision;
}

bool VideoInfoWindowModel::HasTracksSection() const {
  return !video_.audio.empty() || !video_.subtitles.empty() ||
         !video_.data.empty();
}

bool VideoInfoWindowModel::HasMovieSection() const {
  const Tags& t = video_.tags;
  return t.artist || t.director || t.composer || t.albumArtist || t.show ||
         t.seasonNumber || t.episodeId || t.network || t.synopsis || t.genre ||
         t.date || video_.cover || media().copyright ||
         media().rating.value_or(0) > 0 || media().colorLabel ||
         media().creatorTool;
}

bool VideoInfoWindowModel::HasContainerSection() const {
  const Container& c = video_.container;
  return c.name || c.longName || c.duration || c.bitRate || c.creationTime ||
         !c.chapters.empty() || !c.attachments.empty() || !c.programs.empty() ||
         c.encrypted.value_or(false) || c.timecode;
}

void VideoInfoWindowModel::ShowVideoSectionIfHave() {
  if (!HasVideoSection()) return;
  BeginSection(Section::kVideo);
  ShowVideoCodec();
  ShowCodecTag();
  ShowCodecProfile();
  ShowCodecLevel();
  ShowResolution();
  ShowAspectRatio();
  ShowFrameRate();
  ShowFrameCount();
  ShowScanType();
  ShowVideoBitRate();
  ShowRotation();
  ShowStereo3D();
  ShowSpherical();
  EndSection();
}

void VideoInfoWindowModel::ShowColorSectionIfHave() {
  if (!HasColorSection()) return;
  BeginSection(Section::kColor);
  ShowHdrFormat();
  ShowPixelFormat();
  ShowBitDepth();
  ShowChromaSubsampling();
  ShowChromaLocation();
  ShowColorRange();
  ShowColorPrimaries();
  ShowTransfer();
  ShowColorMatrix();
  ShowIccProfile();
  ShowMasteringDisplay();
  ShowContentLightLevel();
  ShowDolbyVision();
  EndSection();
}

void VideoInfoWindowModel::ShowTracksSectionIfHave() {
  if (!HasTracksSection()) return;
  BeginSection(Section::kTracks);
  ShowAudioTracks();
  ShowSubtitleTracks();
  ShowDataTracks();
  EndSection();
}

void VideoInfoWindowModel::ShowMovieSectionIfHave() {
  if (!HasMovieSection()) return;
  BeginSection(Section::kMovie);
  ShowCredits();
  ShowSeriesInfo();
  ShowSynopsis();
  ShowGenre();
  ShowReleaseDate();
  ShowCoverArt();
  ShowCopyright();
  ShowRating();
  ShowColorLabel();
  ShowCreatorTool();
  EndSection();
}

void VideoInfoWindowModel::ShowContainerSectionIfHave() {
  if (!HasContainerSection()) return;
  BeginSection(Section::kContainer);
  ShowContainerType();
  ShowDuration();
  ShowOverallBitRate();
  ShowCreationTime();
  ShowTimecode();
  ShowEncryption();
  ShowChapters();
  ShowAttachments();
  ShowPrograms();
  EndSection();
}

MediaInfoData mediaInfoOf(const VideoInfoData& video) {
  return {
      .title = video.tags.title,
      .subtitle = video.tags.subtitle,
      .copyright = video.tags.copyright,
      .rating = std::nullopt,
      .colorLabel = std::nullopt,
      .creatorTool = video.tags.encoder,
      .comment = video.tags.comment,
      .tags = {},
  };
}

}  // namespace stl::fileinfo::video

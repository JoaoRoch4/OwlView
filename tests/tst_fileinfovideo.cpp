// SPDX-License-Identifier: BSD-3-Clause

// owl::fileinfo::video::probe() on the files of tests/data/media (made by
// its make.sh) and on FFmpeg's FATE samples (fate.cmake): every field
// the file has comes back with its value, and
// every field it does not have stays std::nullopt, so a window never
// draws it.

#include <owl/fileinfo/video/videoinfo.h>

#include <QFile>
#include <QTest>
#include <chrono>
#include <string>

namespace video = owl::fileinfo::video;

namespace {

/** A file of tests/data/media. */
std::string media(const char* name) {
  return std::string(TESTS_DATA_DIR) + "/media/" + name;
}

/** A sample of FFmpeg's FATE suite, downloaded at configure time. */
std::string fate(const char* path) {
  return std::string(TESTS_FATE_DIR) + "/" + path;
}

}  // namespace

class TestFileInfoVideo : public QObject {
  Q_OBJECT

 private slots:
  // A path FFmpeg can't open is no info at all, not an empty one.
  void missingFile() {
    QVERIFY(!video::probe(media("does-not-exist.mp4")).has_value());
  }

  // H.264 in MP4 with SDR colour, AAC and tags.
  void h264Sdr() {
    const auto info = video::probe(media("h264_sdr.mp4"));
    QVERIFY(info.has_value());
    QVERIFY(info->container.duration.has_value());
    QVERIFY(*info->container.duration > std::chrono::milliseconds(900));
    QVERIFY(info->container.bitRate.has_value());
    QCOMPARE(info->tags.title.value_or(""), std::string("Test pattern"));
    QCOMPARE(info->tags.artist.value_or(""), std::string("OwlView tests"));
    QCOMPARE(info->tags.copyright.value_or(""), std::string("CC0"));

    QVERIFY(info->video.has_value());
    const video::VideoStream& v = *info->video;
    QCOMPARE(v.codec.value_or(""), std::string("h264"));
    QCOMPARE(v.codecTag.value_or(""), std::string("avc1"));
    QCOMPARE(v.width.value_or(0), std::int64_t{96});
    QCOMPARE(v.height.value_or(0), std::int64_t{54});
    QVERIFY(v.displayAspect.has_value());
    QCOMPARE(*v.displayAspect, (owl::fileinfo::Fraction{.num = 16, .den = 9}));
    QVERIFY(v.frameRate.has_value());
    QVERIFY(qAbs(v.frameRate->value() - 23.976) < 0.01);
    QCOMPARE(v.pixelFormat.value_or(""), std::string("yuv420p"));
    QCOMPARE(v.bitDepth.value_or(0), 8);
    QCOMPARE(v.chromaSubsampling.value_or(""), std::string("4:2:0"));
    QCOMPARE(v.colorPrimaries.value_or(""), std::string("bt709"));
    QCOMPARE(v.transfer.value_or(""), std::string("bt709"));
    QVERIFY(v.colorRange == video::ColorRange::kLimited);
    // SDR: no HDR section at all.
    QVERIFY(!v.hdr.format.has_value());
    QVERIFY(!v.hdr.masteringDisplay.has_value());
    QVERIFY(!v.hdr.maxCll.has_value());
    QVERIFY(!v.rotation.has_value());
    QVERIFY(!v.stereo3d.has_value());

    QCOMPARE(info->audio.size(), std::size_t{1});
    QCOMPARE(info->audio[0].codec.value_or(""), std::string("aac"));
    QCOMPARE(info->audio[0].sampleRate.value_or(0), std::int64_t{48000});
    QVERIFY(info->audio[0].channels.has_value());
    QVERIFY(info->subtitles.empty());
    QVERIFY(!info->cover.has_value());
  }

  // FATE: HEVC HDR10 with its static metadata in the Matroska header.
  void hdr10StaticMetadata() {
    const std::string path = fate("mkv/hdr10tags-both.mkv");
    if (!QFile::exists(QString::fromStdString(path))) QSKIP("not downloaded");
    const auto info = video::probe(path);
    QVERIFY(info.has_value() && info->video.has_value());
    const video::VideoStream& v = *info->video;
    QCOMPARE(v.codec.value_or(""), std::string("hevc"));
    QCOMPARE(v.colorPrimaries.value_or(""), std::string("bt2020"));
    QCOMPARE(v.transfer.value_or(""), std::string("smpte2084"));
    QVERIFY(v.hdr.format == video::HdrFormat::kHdr10);
    QVERIFY(v.hdr.masteringDisplay.has_value());
    QCOMPARE(v.hdr.masteringDisplay->maxLuminance.value_or(0), 1000.0);
    QVERIFY(qAbs(v.hdr.masteringDisplay->minLuminance.value_or(-1) - 0.01) <
            0.0001);
    QCOMPARE(v.hdr.maxCll.value_or(0), std::int64_t{1000});
    QCOMPARE(v.hdr.maxFall.value_or(0), std::int64_t{300});
    QVERIFY(!v.hdr.dolbyVision.has_value());
  }

  // FATE: Dolby Vision profile 7 (an enhancement layer, HDR10 compatible).
  void dolbyVisionProfile7() {
    const std::string path = fate("mkv/dovi-p7-hvce.mkv");
    if (!QFile::exists(QString::fromStdString(path))) QSKIP("not downloaded");
    const auto info = video::probe(path);
    QVERIFY(info.has_value() && info->video.has_value());
    const video::Hdr& hdr = info->video->hdr;
    QVERIFY(hdr.format == video::HdrFormat::kDolbyVision);
    QVERIFY(hdr.dolbyVision.has_value());
    QCOMPARE(hdr.dolbyVision->profile, 7);
    QCOMPARE(hdr.dolbyVision->level, 6);
    QVERIFY(hdr.dolbyVision->rpu);
    QVERIFY(hdr.dolbyVision->enhancement);
    QCOMPARE(hdr.dolbyVision->compatibility.value_or(-1), 6);
    QCOMPARE(info->video->width.value_or(0), std::int64_t{3840});
  }

  // FATE: Dolby Vision 8.1 in MP4 (hev1), the streaming services' kind.
  void dolbyVisionProfile81() {
    const std::string path = fate("mov/dovi-p81.mp4");
    if (!QFile::exists(QString::fromStdString(path))) QSKIP("not downloaded");
    const auto info = video::probe(path);
    QVERIFY(info.has_value() && info->video.has_value());
    const video::Hdr& hdr = info->video->hdr;
    QVERIFY(hdr.dolbyVision.has_value());
    QCOMPARE(hdr.dolbyVision->profile, 8);
    QCOMPARE(hdr.dolbyVision->level, 4);
    QVERIFY(!hdr.dolbyVision->enhancement);
    QCOMPARE(hdr.dolbyVision->compatibility.value_or(-1), 1);
    QCOMPARE(info->video->codecTag.value_or(""), std::string("hev1"));
  }

  // FATE: a phone video turned by its display matrix: 90° clockwise.
  void displayMatrixRotation() {
    const std::string path = fate("mov/displaymatrix.mov");
    if (!QFile::exists(QString::fromStdString(path))) QSKIP("not downloaded");
    const auto info = video::probe(path);
    QVERIFY(info.has_value() && info->video.has_value());
    QCOMPARE(info->video->rotation.value_or(-1), 90.0);
  }

  // FATE: a 360° video; its stereo record says 2D, which is no 3D at all.
  void spherical() {
    const std::string path = fate("mkv/spherical.mkv");
    if (!QFile::exists(QString::fromStdString(path))) QSKIP("not downloaded");
    const auto info = video::probe(path);
    QVERIFY(info.has_value() && info->video.has_value());
    QCOMPARE(info->video->spherical.value_or(""),
             std::string("tiled equirectangular"));
    QVERIFY(!info->video->stereo3d.has_value());
  }

  // Two audio tracks, two subtitles (one forced), chapters, an attachment.
  void tracks() {
    const auto info = video::probe(media("tracks.mkv"));
    QVERIFY(info.has_value());
    QCOMPARE(info->audio.size(), std::size_t{2});
    QCOMPARE(info->audio[0].codec.value_or(""), std::string("opus"));
    QCOMPARE(info->audio[0].language.value_or(""), std::string("por"));
    QCOMPARE(info->audio[0].title.value_or(""), std::string("Dublado"));
    QVERIFY(info->audio[0].disposition.isDefault);
    QCOMPARE(info->audio[1].language.value_or(""), std::string("eng"));
    QVERIFY(info->audio[1].disposition.original);

    QCOMPARE(info->subtitles.size(), std::size_t{2});
    QCOMPARE(info->subtitles[0].codec.value_or(""), std::string("subrip"));
    QVERIFY(info->subtitles[0].disposition.forced);
    QVERIFY(!info->subtitles[1].disposition.forced);

    QCOMPARE(info->container.chapters.size(), std::size_t{2});
    QCOMPARE(info->container.chapters[0].title.value_or(""),
             std::string("Opening"));
    QCOMPARE(info->container.chapters[1].start,
             std::chrono::microseconds(500000));

    QCOMPARE(info->container.attachments.size(), std::size_t{1});
    QCOMPARE(info->container.attachments[0].fileName.value_or(""),
             std::string("notes.txt"));
    QCOMPARE(info->container.attachments[0].mimeType.value_or(""),
             std::string("text/plain"));
  }

  // A file with nothing but the picture: no tags, no colour, no tracks.
  void bare() {
    const auto info = video::probe(media("bare.mp4"));
    QVERIFY(info.has_value());
    const video::Tags& t = info->tags;
    QVERIFY(!t.title && !t.artist && !t.comment && !t.copyright && !t.encoder &&
            !t.genre && !t.date && !t.synopsis);
    QVERIFY(info->video.has_value());
    QVERIFY(!info->video->colorPrimaries.has_value());
    QVERIFY(!info->video->transfer.has_value());
    QVERIFY(!info->video->colorMatrix.has_value());
    QVERIFY(!info->video->hdr.format.has_value());
    QVERIFY(info->audio.empty());
    QVERIFY(info->subtitles.empty());
    QVERIFY(info->container.chapters.empty());
    QVERIFY(info->container.attachments.empty());
    QVERIFY(!info->container.encrypted.has_value());
  }

  // An MP3's cover is a "video" stream to FFmpeg, but it has no video.
  void mp3CoverIsNoVideo() {
    const auto info = video::probe(media("cover.mp3"));
    QVERIFY(info.has_value());
    QVERIFY(!info->video.has_value());
    QVERIFY(info->cover.has_value());
    QCOMPARE(info->cover->codec.value_or(""), std::string("png"));
    QCOMPARE(info->cover->width.value_or(0), std::int64_t{64});
    QCOMPARE(info->audio.size(), std::size_t{1});
    QCOMPARE(info->audio[0].codec.value_or(""), std::string("mp3"));
  }
};

QTEST_MAIN(TestFileInfoVideo)
#include "tst_fileinfovideo.moc"

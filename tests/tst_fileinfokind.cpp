// SPDX-License-Identifier: BSD-3-Clause

// owl::fileinfo::classify() and kindOf(): what a file is, by what it holds
// (the prompt's Phase 2: by the content, not the extension). An MP3 with a
// cover is audio, a GIF or a HEIC is a picture though FFmpeg sees a video
// stream, and an MP4 stays a video though Exiv2's BMFF takes every file
// with an ftyp box.

#include <owl/fileinfo/classify.h>
#include <owl/fileinfo/video/videoinfo.h>

#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>
#include <optional>
#include <string>

namespace fi = owl::fileinfo;
namespace video = owl::fileinfo::video;

namespace {

/** A file of tests/data/media. */
std::string media(const char* name) {
  return std::string(TESTS_DATA_DIR) + "/media/" + name;
}

/** What FFmpeg reads of location, classified. */
fi::Kind kindOfFile(const std::string& location) {
  return fi::classify(location, video::probe(location));
}

/** A probe with a container of name (and brand) and nothing in it. */
video::VideoInfoData probed(const char* name, const char* brand = nullptr) {
  video::VideoInfoData data;
  data.container.name = name;
  if (brand != nullptr) data.container.brand = brand;
  return data;
}

video::VideoStream aStream() {
  video::VideoStream stream;
  stream.codec = "hevc";
  stream.width = 4032;
  stream.height = 3024;
  return stream;
}

video::AudioTrack anAudioTrack() {
  return {.index = 0,
          .codec = "mp3",
          .profile = std::nullopt,
          .language = std::nullopt,
          .title = std::nullopt,
          .channels = "stereo",
          .sampleRate = 44100,
          .bitRate = std::nullopt,
          .disposition = {}};
}

}  // namespace

class TestFileInfoKind : public QObject {
  Q_OBJECT

 private slots:
  // Nothing FFmpeg could open and no picture: a plain file.
  void nothingReadIsAFile() {
    QCOMPARE(fi::kindOf(std::nullopt, false), fi::Kind::kFile);
  }

  // Exiv2's word comes first: a RAW, which FFmpeg can't open.
  void exiv2PictureIsAnImage() {
    QCOMPARE(fi::kindOf(std::nullopt, true), fi::Kind::kImage);
  }

  // FFmpeg's image demuxers, still or animated, are pictures.
  void imageDemuxersArePictures() {
    for (const char* name : {"image2", "png_pipe", "jpeg_pipe", "webp_pipe",
                             "gif", "apng", "jpegxl_anim"}) {
      video::VideoInfoData data = probed(name);
      data.video = aStream();
      QVERIFY2(fi::isPictureContainer(data.container), name);
      QCOMPARE(fi::kindOf(data, false), fi::Kind::kImage);
    }
  }

  // A HEIC opens with the mov demuxer, as an MP4 does: the brand tells.
  void heifBrandIsAPicture() {
    for (const char* brand : {"heic", "mif1", "avif", "avis", "msf1", "crx"}) {
      video::VideoInfoData data = probed("mov,mp4,m4a,3gp,3g2,mj2", brand);
      data.video = aStream();
      QCOMPARE(fi::kindOf(data, false), fi::Kind::kImage);
    }
  }

  // The same demuxer with a video's brand is a video.
  void mp4BrandIsAVideo() {
    for (const char* brand : {"isom", "mp42", "qt"}) {
      video::VideoInfoData data = probed("mov,mp4,m4a,3gp,3g2,mj2", brand);
      data.video = aStream();
      QVERIFY(!fi::isPictureContainer(data.container));
      QCOMPARE(fi::kindOf(data, false), fi::Kind::kVideo);
    }
  }

  // Audio tracks alone are an audio; a cover is kept apart, no video.
  void audioWithACoverIsAudio() {
    video::VideoInfoData data = probed("mp3");
    data.audio = {anAudioTrack()};
    data.cover = video::Cover{};
    QCOMPARE(fi::kindOf(data, false), fi::Kind::kAudio);
  }

  // Only subtitles (an .srt): neither picture, video nor audio.
  void subtitlesAloneAreAFile() {
    video::VideoInfoData data = probed("srt");
    data.subtitles = {{.index = 0,
                       .codec = "subrip",
                       .language = std::nullopt,
                       .title = std::nullopt,
                       .disposition = {}}};
    QCOMPARE(fi::kindOf(data, false), fi::Kind::kFile);
  }

  // FFmpeg's text art (tty claims .txt, bin .bin) is no video.
  void textArtIsAFile() {
    for (const char* name : {"tty", "bin", "xbin", "adf", "idf"}) {
      video::VideoInfoData data = probed(name);
      data.video = aStream();
      QCOMPARE(fi::kindOf(data, false), fi::Kind::kFile);
    }
  }

  // The real files: an MP4 stays a video, though Exiv2 built with BMFF
  // takes every file with an ftyp box (isBmffType()).
  void realVideosAreVideos() {
    QCOMPARE(kindOfFile(media("h264_sdr.mp4")), fi::Kind::kVideo);
    QCOMPARE(kindOfFile(media("bare.mp4")), fi::Kind::kVideo);
    QCOMPARE(kindOfFile(media("tracks.mkv")), fi::Kind::kVideo);
  }

  // The MP3 with a PNG cover: FFmpeg's "video" stream is the cover.
  void realMp3WithCoverIsAudio() {
    QCOMPARE(kindOfFile(media("cover.mp3")), fi::Kind::kAudio);
  }

  // A PNG: Exiv2 and FFmpeg both say picture.
  void realPngIsAnImage() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("dot.png"));
    QImage image(4, 4, QImage::Format_ARGB32);
    image.fill(Qt::red);
    QVERIFY(image.save(path));
    QVERIFY(fi::isPicture(path.toStdString()));
    QCOMPARE(kindOfFile(path.toStdString()), fi::Kind::kImage);
  }

  // Text, and a path that isn't there: plain files, no picture.
  void textAndMissingAreFiles() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("notes.txt"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("plain words\n");
    file.close();
    QVERIFY(!fi::isPicture(path.toStdString()));
    QCOMPARE(kindOfFile(path.toStdString()), fi::Kind::kFile);
    QCOMPARE(kindOfFile(media("does-not-exist.png")), fi::Kind::kFile);
  }

  // Exiv2 reads paths: a URL is never its picture.
  void aUrlIsNoExiv2Picture() {
    QVERIFY(!fi::isPicture("https://example.com/photo.jpg"));
  }
};

QTEST_GUILESS_MAIN(TestFileInfoKind)
#include "tst_fileinfokind.moc"

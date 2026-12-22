// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QImage>
#include <QImageReader>
#include <QSize>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include "mediakind.h"

Q_DECLARE_METATYPE(owl::media::formats::MediaKind)

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestMediaKind : public QObject {
  Q_OBJECT

 private slots:
  // The audio files the app lists and plays (the browser, "Add folder", the
  // home screen), by the MIME database's names: FFmpeg on the phone decodes
  // them all (flac, ac3, eac3, dca, vorbis, opus, aac, mp3, wav…).
  void audioFormatsAreAudio_data() {
    QTest::addColumn<QString>("name");
    for (const char* name :
         {"song.mp3", "song.m4a", "song.aac", "song.flac", "song.ac3",
          "song.eac3", "song.dts", "song.ogg", "song.oga", "song.opus",
          "song.wav", "song.aiff", "song.wma", "song.mka", "song.ape",
          "song.wv", "SONG.FLAC",
          // Not in the MIME database: mediakind.cpp's own list.
          "song.ec3", "song.thd", "song.tta", "song.dsf", "SONG.EAC3"}) {
      QTest::newRow(name) << QString::fromLatin1(name);
    }
  }

  void audioFormatsAreAudio() {
    QFETCH(QString, name);
    QCOMPARE(owl::media::formats::mediaKindOf(name),
             owl::media::formats::MediaKind::kAudio);
  }

  void videosAndOthers_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<owl::media::formats::MediaKind>("kind");
    QTest::newRow("mp4") << QStringLiteral("a.mp4")
                         << owl::media::formats::MediaKind::kVideo;
    QTest::newRow("mkv") << QStringLiteral("a.mkv")
                         << owl::media::formats::MediaKind::kVideo;
    QTest::newRow("webm") << QStringLiteral("a.webm")
                          << owl::media::formats::MediaKind::kVideo;
    QTest::newRow("png") << QStringLiteral("a.png")
                         << owl::media::formats::MediaKind::kImage;
    QTest::newRow("txt") << QStringLiteral("a.txt")
                         << owl::media::formats::MediaKind::kNone;
    QTest::newRow("cue") << QStringLiteral("a.cue")
                         << owl::media::formats::MediaKind::kNone;
  }

  void videosAndOthers() {
    QFETCH(QString, name);
    QFETCH(owl::media::formats::MediaKind, kind);
    QCOMPARE(owl::media::formats::mediaKindOf(name), kind);
  }

  // The answers are kept by extension (2026-10-25): asked again, in another
  // case or under another folder, the same; a dot in a folder's name is no
  // extension of the file.
  void keptByExtension() {
    for (int round = 0; round < 2; ++round) {
      QCOMPARE(owl::media::formats::mediaKindOf(QStringLiteral("a.mp4")),
               owl::media::formats::MediaKind::kVideo);
      QCOMPARE(owl::media::formats::mediaKindOf(QStringLiteral("/x/B.MP4")),
               owl::media::formats::MediaKind::kVideo);
      QCOMPARE(owl::media::formats::mediaKindOf(QStringLiteral("c.Flac")),
               owl::media::formats::MediaKind::kAudio);
      QCOMPARE(
          owl::media::formats::mediaKindOf(QStringLiteral("/movies.mp4/clip")),
          owl::media::formats::MediaKind::kNone);
      QCOMPARE(owl::media::formats::mediaKindOf(QStringLiteral("noextension")),
               owl::media::formats::MediaKind::kNone);
      QCOMPARE(owl::media::formats::mediaKindOf(QStringLiteral("d.txt")),
               owl::media::formats::MediaKind::kNone);
    }
  }

  void animatedAndVector_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("animated");
    QTest::addColumn<bool>("vector");
    QTest::newRow("gif") << "/a/b.gif" << true << false;
    QTest::newRow("GIF") << "/a/b.GIF" << true << false;
    QTest::newRow("webp") << "/a/b.webp" << true << false;
    QTest::newRow("avif") << "/a/b.avif" << true << false;
    QTest::newRow("jxl") << "/a/b.jxl" << true << false;
    QTest::newRow("png") << "/a/b.png" << false << false;
    QTest::newRow("svg") << "/a/b.svg" << false << true;
    QTest::newRow("video") << "/a/b.mp4" << false << false;
    QTest::newRow("a folder's dot") << "/a.gif/b" << false << false;
    QTest::newRow("a query")
        << "https://x.com/b.gif?width=1200&s=1" << false << false;
  }
  // Kept by extension with the kind: the second answer, from the kept one, is
  // the first's.
  void animatedAndVector() {
    QFETCH(QString, name);
    QFETCH(bool, animated);
    QFETCH(bool, vector);
    for (int turn = 0; turn < 2; ++turn) {
      QCOMPARE(owl::media::formats::isAnimatedImage(name), animated);
      QCOMPARE(owl::media::formats::isVectorImage(name), vector);
    }
  }

  // A picture past Qt's 256 MB once decoded (the user, 2026-12-20: "uma
  // tirinha nao caregou por causa desse limite"): Qt's PNG reader decodes
  // the whole picture even for a small size, here 9000 x 9000, 324 MB.
  // Refused at Qt's own limit, read at the app's.
  void largePicturesDecode() {
    const QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("large.png"));
    const QColor color(30, 90, 120);
    {
      QImage made(9000, 9000, QImage::Format_RGB32);
      made.fill(color);
      QVERIFY(made.save(path));
    }
    QImageReader::setAllocationLimit(256);
    QImageReader refused(path);
    refused.setScaledSize(QSize(90, 90));
    QVERIFY(refused.read().isNull());

    owl::media::formats::allowLargePictures();
    QCOMPARE(QImageReader::allocationLimit(),
             owl::media::formats::kPictureLimitMb);
    QImageReader reader(path);
    reader.setScaledSize(QSize(90, 90));
    const QImage read = reader.read();
    QCOMPARE(read.size(), QSize(90, 90));
    QCOMPARE(read.pixelColor(45, 45), color);
  }
};

QTEST_MAIN(TestMediaKind)
#include "tst_mediakind.moc"

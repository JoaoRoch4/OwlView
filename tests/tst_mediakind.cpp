// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>

#include "mediakind.h"

Q_DECLARE_METATYPE(MediaKind)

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
    QCOMPARE(mediaKindOf(name), MediaKind::kAudio);
  }

  void videosAndOthers_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<MediaKind>("kind");
    QTest::newRow("mp4") << QStringLiteral("a.mp4") << MediaKind::kVideo;
    QTest::newRow("mkv") << QStringLiteral("a.mkv") << MediaKind::kVideo;
    QTest::newRow("webm") << QStringLiteral("a.webm") << MediaKind::kVideo;
    QTest::newRow("png") << QStringLiteral("a.png") << MediaKind::kImage;
    QTest::newRow("txt") << QStringLiteral("a.txt") << MediaKind::kNone;
    QTest::newRow("cue") << QStringLiteral("a.cue") << MediaKind::kNone;
  }

  void videosAndOthers() {
    QFETCH(QString, name);
    QFETCH(MediaKind, kind);
    QCOMPARE(mediaKindOf(name), kind);
  }

  // The answers are kept by extension (2026-10-25): asked again, in another
  // case or under another folder, the same; a dot in a folder's name is no
  // extension of the file.
  void keptByExtension() {
    for (int round = 0; round < 2; ++round) {
      QCOMPARE(mediaKindOf(QStringLiteral("a.mp4")), MediaKind::kVideo);
      QCOMPARE(mediaKindOf(QStringLiteral("/x/B.MP4")), MediaKind::kVideo);
      QCOMPARE(mediaKindOf(QStringLiteral("c.Flac")), MediaKind::kAudio);
      QCOMPARE(mediaKindOf(QStringLiteral("/movies.mp4/clip")),
               MediaKind::kNone);
      QCOMPARE(mediaKindOf(QStringLiteral("noextension")), MediaKind::kNone);
      QCOMPARE(mediaKindOf(QStringLiteral("d.txt")), MediaKind::kNone);
    }
  }
};

QTEST_MAIN(TestMediaKind)
#include "tst_mediakind.moc"

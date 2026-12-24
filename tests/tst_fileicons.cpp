// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>

#include "fileicons.h"
#include "mediakind.h"

using owl::media::formats::FileIcons;
namespace ItemKind = owl::media::formats::ItemKind;

// Which icon stands for a file with no picture (the user, 2026-12-23).
class TestFileIcons : public QObject {
  Q_OBJECT

 private slots:
  void byExtensionThenByKind_data() {
    QTest::addColumn<QString>("extension");
    QTest::addColumn<int>("kind");
    QTest::addColumn<QString>("icon");
    const auto row = [](const char* extension, ItemKind::Kind kind,
                        const char* icon) {
      QTest::addRow("%s %d", extension, static_cast<int>(kind))
          << QString::fromLatin1(extension) << static_cast<int>(kind)
          << QString::fromLatin1(icon);
    };
    // Its own, in any case.
    row("mkv", ItemKind::Video, "cone");
    row("MKV", ItemKind::Video, "cone");
    row("wmv", ItemKind::Video, "film");
    row("wav", ItemKind::Audio, "wave");
    row("png", ItemKind::Image, "png");
    row("gif", ItemKind::Image, "gif");
    row("svg", ItemKind::Image, "vector");
    row("dng", ItemKind::Image, "raw");
    row("x3f", ItemKind::Image, "raw");
    // The kind's.
    row("mp4", ItemKind::Video, "video");
    row("mp3", ItemKind::Audio, "music");
    row("jpg", ItemKind::Image, "picture");
    // A link, with no extension or a stream's.
    row("", ItemKind::Link, "video");
    row("", ItemKind::Audio, "music");
    // A download: only the extension is known, or not even that yet.
    row("m4a", ItemKind::None, "music");
    row("webp", ItemKind::None, "picture");
    row("mp4", ItemKind::None, "video");
    row("", ItemKind::None, "video");
  }

  void byExtensionThenByKind() {
    QFETCH(QString, extension);
    QFETCH(int, kind);
    QTEST(FileIcons::nameOf(extension, static_cast<ItemKind::Kind>(kind)),
          "icon");
  }

  // The small icon over a thumbnail (the user, 2026-12-24): a video's, a
  // picture's or a GIF's, and none for the rest.
  void theKindOverAThumbnail_data() {
    QTest::addColumn<QString>("extension");
    QTest::addColumn<int>("kind");
    QTest::addColumn<QString>("icon");
    const auto row = [](const char* extension, ItemKind::Kind kind,
                        const char* icon) {
      QTest::addRow("%s %d", extension, static_cast<int>(kind))
          << QString::fromLatin1(extension) << static_cast<int>(kind)
          << QString::fromLatin1(icon);
    };
    row("mkv", ItemKind::Video, "video");
    row("jpg", ItemKind::Image, "image");
    row("GIF", ItemKind::Image, "gif");
    row("gif", ItemKind::None, "gif");
    row("mp4", ItemKind::None, "video");  // The drawers know only this.
    row("webp", ItemKind::None, "image");
    row("mp3", ItemKind::Audio, "");
    row("m4a", ItemKind::None, "");
    row("", ItemKind::Link, "");
    row("", ItemKind::None, "");
  }

  void theKindOverAThumbnail() {
    QFETCH(QString, extension);
    QFETCH(int, kind);
    QTEST(FileIcons::kindOf(extension, static_cast<ItemKind::Kind>(kind)),
          "icon");
  }
};

QTEST_GUILESS_MAIN(TestFileIcons)
#include "tst_fileicons.moc"

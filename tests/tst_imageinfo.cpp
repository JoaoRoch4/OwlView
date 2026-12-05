// SPDX-License-Identifier: BSD-3-Clause

#include <QBuffer>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "imageinfo.h"

namespace {

QStringList titles(const QList<owl::presentation::ui::InfoSection>& sections) {
  QStringList found;
  for (const owl::presentation::ui::InfoSection& section : sections)
    found.append(section.title);
  return found;
}

// The value of the row labelled label, in any section.
QString value(const QList<owl::presentation::ui::InfoSection>& sections,
              const QString& label) {
  for (const owl::presentation::ui::InfoSection& section : sections) {
    for (const owl::presentation::ui::InfoRow& row : section.rows) {
      if (row.label == label) return row.value;
    }
  }
  return {};
}

// A JPEG of width × height whose EXIF says "turn 90° clockwise to show"
// (Orientation 6), as a phone held upright saves it.
QByteArray turnedJpeg(int width, int height) {
  QImage image(width, height, QImage::Format_RGB32);
  image.fill(Qt::darkGray);
  QByteArray jpeg;
  QBuffer buffer(&jpeg);
  buffer.open(QIODevice::WriteOnly);
  image.save(&buffer, "JPEG");
  // An APP1 Exif segment right after SOI: a big-endian TIFF header ("MM")
  // and one IFD entry, Orientation (0x0112), SHORT, 6.
  const char exif[] = {
      '\xFF', '\xE1', '\x00', '\x22', '\x45', '\x78', '\x69', '\x66', '\x00',
      '\x00', '\x4D', '\x4D', '\x00', '\x2A', '\x00', '\x00', '\x00', '\x08',
      '\x00', '\x01', '\x01', '\x12', '\x00', '\x03', '\x00', '\x00', '\x00',
      '\x01', '\x00', '\x06', '\x00', '\x00', '\x00', '\x00', '\x00', '\x00',
  };
  jpeg.insert(2, QByteArray(exif, sizeof(exif)));
  return jpeg;
}

}  // namespace

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestImageInfo : public QObject {
  Q_OBJECT

 private slots:
  void imageSectionsNameTheFileAndPicture() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("Pictures")));
    const QString path = dir.filePath(QStringLiteral("Pictures/shot.png"));
    QImage image(640, 480, QImage::Format_RGB32);
    image.fill(Qt::darkGray);
    QVERIFY(image.save(path, "PNG"));

    const QList<owl::presentation::ui::InfoSection> sections =
        owl::media::playback::imageSections(QUrl::fromLocalFile(path), false,
                                            dir.path());
    QCOMPARE(titles(sections),
             QStringList({QStringLiteral("File"), QStringLiteral("Picture")}));
    QCOMPARE(value(sections, QStringLiteral("Name")),
             QStringLiteral("shot.png"));
    QCOMPARE(value(sections, QStringLiteral("Format")), QStringLiteral("PNG"));
    QCOMPARE(value(sections, QStringLiteral("Folder")),
             QStringLiteral("Storage/Pictures"));
    QCOMPARE(value(sections, QStringLiteral("Resolution")),
             QStringLiteral("640 × 480"));
    QCOMPARE(value(sections, QStringLiteral("Orientation")),
             QStringLiteral("Normal"));
    QCOMPARE(value(sections, QStringLiteral("Animated")), QStringLiteral("No"));
    QVERIFY(!value(sections, QStringLiteral("Size")).isEmpty());
  }

  void exifRotatedPhotoSaysAsTaken() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("upright.jpg"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write(turnedJpeg(640, 480)) > 0);
    file.close();

    const QList<owl::presentation::ui::InfoSection> sections =
        owl::media::playback::imageSections(QUrl::fromLocalFile(path), true,
                                            QString());
    QCOMPARE(value(sections, QStringLiteral("Format")), QStringLiteral("JPEG"));
    QCOMPARE(value(sections, QStringLiteral("Orientation")),
             QStringLiteral("As taken (EXIF)"));
    // Stored 640 × 480, shown turned.
    QCOMPARE(value(sections, QStringLiteral("Resolution")),
             QStringLiteral("480 × 640"));
    QCOMPARE(value(sections, QStringLiteral("Animated")),
             QStringLiteral("Yes"));
    // Outside the storage: the whole folder.
    QCOMPARE(value(sections, QStringLiteral("Folder")),
             QFileInfo(path).absolutePath());
  }

  // Twice as tall as wide or more: a strip to scroll, not a page.
  void longImagesAreTwiceAsTallAsWide() {
    QVERIFY(owl::media::playback::isLongImage(
        QSize(800, 30000)));  // A webtoon's strip.
    QVERIFY(
        owl::media::playback::isLongImage(QSize(720, 1440)));  // Exactly twice.
    QVERIFY(!owl::media::playback::isLongImage(QSize(720, 1439)));
    QVERIFY(!owl::media::playback::isLongImage(
        QSize(1000, 1500)));  // A comic's page.
    QVERIFY(!owl::media::playback::isLongImage(QSize(1920, 1080)));
    QVERIFY(!owl::media::playback::isLongImage(QSize()));  // Unknown.
    QVERIFY(!owl::media::playback::isLongImage(QSize(0, 100)));
  }
};

QTEST_MAIN(TestImageInfo)
#include "tst_imageinfo.moc"

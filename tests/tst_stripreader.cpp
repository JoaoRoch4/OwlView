// SPDX-License-Identifier: BSD-3-Clause

#include <QBuffer>
#include <QByteArray>
#include <QColor>
#include <QFile>
#include <QIODevice>
#include <QImage>
#include <QImageIOHandler>
#include <QImageReader>
#include <QObject>
#include <QQuickImageResponse>
#include <QQuickTextureFactory>
#include <QSize>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <cmath>
#include <memory>
#include <vector>

#include "resourceaddresses.h"
#include "stripreader.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

namespace images = owl::media::images;

/** A block asked of a reader, and how many times it finished. */
struct Asked {
  std::unique_ptr<images::StripResponse> response;
  int finished = 0;

  Asked() = default;
  Asked(const Asked&) = delete;
  Asked& operator=(const Asked&) = delete;
  /** One still asked (a test failed first) is dropped and waited for: the
   * reader's thread may still finish it. */
  ~Asked() {
    if (finished != 0 || !response) return;
    response->cancel();
    if (!QTest::qWaitFor([this] { return finished != 0; }, 10000)) {
      qFatal("a block never finished");
    }
  }
};

/** The provider's id of block index of path shown width x height. */
QString idOf(const QString& path, int width, int height, int index) {
  return images::StripReader::address(QUrl::fromLocalFile(path), width, height,
                                      index)
      .toString()
      .mid(QStringLiteral(OWL_STRIP_URL).size());
}

/** Asks reader for a block; its finishing counted on this thread. */
std::unique_ptr<Asked> ask(const std::shared_ptr<images::StripReader>& reader,
                           const QString& path, int width, int height,
                           int index) {
  auto asked = std::make_unique<Asked>();
  asked->response = std::make_unique<images::StripResponse>(reader);
  Asked* raw = asked.get();
  QObject::connect(raw->response.get(), &QQuickImageResponse::finished,
                   raw->response.get(), [raw] { ++raw->finished; });
  const auto key = images::StripReader::keyOf(idOf(path, width, height, index));
  if (key) reader->request(raw->response.get(), *key);
  return asked;
}

/** The picture a finished request came with. */
QImage imageOf(const Asked& asked) {
  const std::unique_ptr<QQuickTextureFactory> factory(
      asked.response->textureFactory());
  return factory ? factory->image() : QImage();
}

/** Whether every request finished, waiting up to 10 s. */
bool allFinished(const std::vector<std::unique_ptr<Asked>>& all) {
  const auto done = [&all] {
    for (const auto& asked : all) {
      if (asked->finished != 1) return false;
    }
    return true;
  };
  return QTest::qWaitFor(done, 10000);
}

/** The green of row y of a gradient picture height rows tall. */
int greenOf(int y, int height) { return y * 255 / (height - 1); }

/** The red of column x of a gradient picture width columns wide. */
int redOf(int x, int width) { return x * 255 / (width - 1); }

/**
 * jpeg with an EXIF orientation (an APP1 segment after its JFIF one): Qt's
 * writer turns the pixels themselves instead of writing it.
 */
QByteArray withOrientation(const QByteArray& jpeg, int orientation) {
  // TIFF, big-endian: one directory of one entry, the orientation (0x0112,
  // a SHORT), then no next directory.
  QByteArray tiff = QByteArray::fromHex(
      "4d4d002a00000008"      // "MM", 42, the directory at 8
      "0001"                  // one entry
      "011200030000000100");  // orientation, SHORT, one value:
  tiff.append(static_cast<char>(orientation));
  tiff.append(
      QByteArray::fromHex("0000"         // the value's padding
                          "00000000"));  // no next directory
  const QByteArray exif = QByteArray("Exif", 4) + QByteArray(2, '\0') + tiff;
  const auto length = static_cast<int>(exif.size() + 2);
  QByteArray segment;
  segment.append(static_cast<char>(0xFF));
  segment.append(static_cast<char>(0xE1));
  segment.append(static_cast<char>(length >> 8));
  segment.append(static_cast<char>(length & 0xFF));
  segment.append(exif);
  // After the start (2 bytes) and the JFIF segment when there is one.
  qsizetype at = 2;
  if (jpeg.size() > 6 && static_cast<uchar>(jpeg[2]) == 0xFF &&
      static_cast<uchar>(jpeg[3]) == 0xE0) {
    at = 4 + ((static_cast<uchar>(jpeg[4]) << 8) | static_cast<uchar>(jpeg[5]));
  }
  QByteArray out = jpeg;
  out.insert(at, segment);
  return out;
}

/** A PNG of size, red growing to the right and green down. */
QString gradientPng(const QTemporaryDir& dir, QSize size) {
  QImage image(size, QImage::Format_RGB32);
  for (int y = 0; y < size.height(); ++y) {
    for (int x = 0; x < size.width(); ++x) {
      image.setPixel(
          x, y, qRgb(redOf(x, size.width()), greenOf(y, size.height()), 128));
    }
  }
  const QString path = dir.filePath(QStringLiteral("gradient.png"));
  image.save(path, "PNG");
  return path;
}

}  // namespace

// A long picture read in blocks of 256 rows at the width it is shown, top to
// bottom in one pass (the user, 2026-12-20: "faz um leitor em c++ que
// constroi em blocos de 256"), the reader ComicView and LongPicture ask.
class TestStripReader : public QObject {
  Q_OBJECT

 private slots:
  void addressesAndCounts() {
    QCOMPARE(images::StripReader::blockCount(3000), 12);
    QCOMPARE(images::StripReader::blockCount(256), 1);
    QCOMPARE(images::StripReader::blockCount(0), 0);
    const QUrl file = QUrl::fromLocalFile(QStringLiteral("/tmp/a b.png"));
    const auto key = images::StripReader::keyOf(
        images::StripReader::address(file, 150, 3000, 11)
            .toString()
            .mid(QStringLiteral(OWL_STRIP_URL).size()));
    QVERIFY(key);
    QCOMPARE(key->file, QStringLiteral("/tmp/a b.png"));
    QCOMPARE(key->width, 150);
    QCOMPARE(key->height, 3000);
    QCOMPARE(key->index, 11);
    // No block past the last, no link.
    QVERIFY(images::StripReader::address(file, 150, 3000, 12).isEmpty());
    QVERIFY(images::StripReader::address(
                QUrl(QStringLiteral("https://example.com/a.png")), 150, 3000, 0)
                .isEmpty());
    QVERIFY(!images::StripReader::keyOf(QStringLiteral("nothing")));
    // The provider answers an id that is no block at once, with an error.
    images::StripProvider provider(std::make_shared<images::StripReader>());
    const std::unique_ptr<QQuickImageResponse> response(
        provider.requestImageResponse(QStringLiteral("nothing"), QSize()));
    QVERIFY(!response->errorString().isEmpty());
  }

  // Every block at the view's width, the last one shorter, its colours the
  // picture's rows averaged two by two.
  void blocksCoverThePicture() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QSize stored(300, 6000);
    const QString path = gradientPng(dir, stored);
    const auto reader = std::make_shared<images::StripReader>();
    std::vector<std::unique_ptr<Asked>> all;
    for (int index = 0; index < 12; ++index) {
      all.push_back(ask(reader, path, 150, 3000, index));
    }
    QVERIFY(allFinished(all));
    for (int index = 0; index < 12; ++index) {
      const QImage block = imageOf(*all[static_cast<std::size_t>(index)]);
      QCOMPARE(block.size(), QSize(150, index < 11 ? 256 : 3000 - 11 * 256));
      for (const int row : {0, block.height() / 2, block.height() - 1}) {
        const int shown = index * 256 + row;
        const double green = (greenOf(2 * shown, stored.height()) +
                              greenOf(2 * shown + 1, stored.height())) /
                             2.0;
        for (const int column : {0, 75, 149}) {
          const double red = (redOf(2 * column, stored.width()) +
                              redOf(2 * column + 1, stored.width())) /
                             2.0;
          const QRgb pixel = block.pixel(column, row);
          QVERIFY2(std::abs(qGreen(pixel) - green) <= 1.0,
                   qPrintable(QStringLiteral("block %1 row %2: green %3")
                                  .arg(index)
                                  .arg(row)
                                  .arg(qGreen(pixel))));
          QVERIFY(std::abs(qRed(pixel) - red) <= 1.0);
          QCOMPARE(qBlue(pixel), 128);
        }
      }
    }
  }

  // Asked from the bottom up, as Qt's reader thread hands a list's blocks
  // over, they are still read top to bottom in one pass; one asked again
  // comes from those kept, not from the file.
  void onePassFromTopToBottom() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = gradientPng(dir, QSize(300, 6000));
    const auto reader = std::make_shared<images::StripReader>();
    std::vector<std::unique_ptr<Asked>> all;
    for (int index = 5; index >= 0; --index) {
      all.push_back(ask(reader, path, 150, 3000, index));
    }
    QVERIFY(allFinished(all));
    QCOMPARE(reader->made(), 6);
    QCOMPARE(reader->restarts(), 0);
    const auto again = ask(reader, path, 150, 3000, 2);
    QCOMPARE(again->finished, 1);  // At once, from those kept.
    QCOMPARE(imageOf(*again).size(), QSize(150, 256));
    QCOMPARE(reader->made(), 6);
  }

  // A request dropped while it waits finishes at once, with no picture;
  // the others still come.
  void aCancelledRequestFinishes() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = gradientPng(dir, QSize(300, 6000));
    const auto reader = std::make_shared<images::StripReader>();
    std::vector<std::unique_ptr<Asked>> all;
    for (int index = 0; index < 4; ++index) {
      all.push_back(ask(reader, path, 150, 3000, index));
    }
    all.back()->response->cancel();
    QVERIFY(allFinished(all));
    QCOMPARE(all.back()->response->errorString(), QStringLiteral("cancelled"));
    QVERIFY(imageOf(*all.back()).isNull());
    QCOMPARE(imageOf(*all.front()).size(), QSize(150, 256));
    QCOMPARE(reader->made(), 3);
  }

  // A tall PNG costs a few rows at a time, not the whole picture (64 MB
  // decoded here).
  void aTallPictureCostsAFewRows() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage image(QSize(1000, 16000), QImage::Format_RGB32);
    image.fill(QColor(30, 90, 120));
    const QString path = dir.filePath(QStringLiteral("tall.png"));
    QVERIFY(image.save(path, "PNG"));
    image = QImage();
    const auto reader = std::make_shared<images::StripReader>();
    std::vector<std::unique_ptr<Asked>> all;
    for (int index = 0; index < 32; ++index) {
      all.push_back(ask(reader, path, 500, 8000, index));
    }
    QVERIFY(allFinished(all));
    QCOMPARE(reader->restarts(), 0);
    QVERIFY(reader->peakBytes() > 0);
    QVERIFY2(reader->peakBytes() < std::size_t{2} << 20,
             qPrintable(QString::number(reader->peakBytes())));
    const QImage last = imageOf(*all.back());
    QCOMPARE(last.size(), QSize(500, 8000 - 31 * 256));
    QCOMPARE(last.pixelColor(250, 32), QColor(30, 90, 120));
  }

  // A picture narrower than the view comes at its own width: the GPU
  // stretches it, the scaler would pick the nearest pixel.
  void aNarrowPictureIsNotEnlarged() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = gradientPng(dir, QSize(100, 1000));
    const auto reader = std::make_shared<images::StripReader>();
    std::vector<std::unique_ptr<Asked>> all;
    all.push_back(ask(reader, path, 200, 2000, 0));
    QVERIFY(allFinished(all));
    QCOMPARE(imageOf(*all.front()).size(), QSize(100, 128));
  }

  // A JPEG turned by its EXIF orientation is read whole once, turned, and
  // cut into every block: the others come from those kept.
  void aTurnedPictureIsReadWhole() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // Stored wide, left red and right blue; shown turned a quarter clockwise
    // (60 x 600), red on top.
    QImage image(QSize(600, 60), QImage::Format_RGB32);
    image.fill(Qt::blue);
    for (int y = 0; y < 60; ++y) {
      for (int x = 0; x < 300; ++x) image.setPixel(x, y, qRgb(255, 0, 0));
    }
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QVERIFY(image.save(&buffer, "JPEG", 95));
    const QString path = dir.filePath(QStringLiteral("turned.jpg"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    // 6: turned a quarter clockwise to be shown.
    file.write(withOrientation(jpeg, 6));
    file.close();
    // Qt reads the orientation too.
    QCOMPARE(QImageReader(path).transformation(),
             QImageIOHandler::TransformationRotate90);
    const auto reader = std::make_shared<images::StripReader>();
    std::vector<std::unique_ptr<Asked>> all;
    all.push_back(ask(reader, path, 60, 600, 0));
    QVERIFY(allFinished(all));
    const QImage top = imageOf(*all.front());
    QCOMPARE(top.size(), QSize(60, 256));
    QVERIFY(qRed(top.pixel(30, 128)) > 200);
    QVERIFY(qBlue(top.pixel(30, 128)) < 60);
    const auto bottom = ask(reader, path, 60, 600, 2);
    QCOMPARE(bottom->finished, 1);  // At once, from those kept.
    const QImage foot = imageOf(*bottom);
    QCOMPARE(foot.size(), QSize(60, 600 - 2 * 256));
    QVERIFY(qBlue(foot.pixel(30, 40)) > 200);
    QVERIFY(qRed(foot.pixel(30, 40)) < 60);
    QCOMPARE(reader->made(), 1);
  }
};

QTEST_MAIN(TestStripReader)
#include "tst_stripreader.moc"

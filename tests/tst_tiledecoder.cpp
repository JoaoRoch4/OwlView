// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::image::TileDecoder: reading a picture's tiles off the
// GUI thread, by region when the format can, else one whole level at a time.
#include <QColor>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QPoint>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "owl/external/qt/image/tiledecoder.h"

using owl::external::qt::image::TileDecoder;
using owl::external::qt::image::TileImage;
using owl::external::qt::image::TileKey;

namespace {

// The colour of level-0 block (column, row) in the test pictures.
QColor blockColor(int column, int row) {
  return {(column * 60 + 20) % 256, (row * 80 + 20) % 256, 128};
}

// A picture whose every 512-px block is painted with its own colour.
QImage blocks(QSize size) {
  QImage image(size, QImage::Format_RGB32);
  for (int y = 0; y < size.height(); ++y) {
    for (int x = 0; x < size.width(); ++x) {
      image.setPixelColor(x, y, blockColor(x / 512, y / 512));
    }
  }
  return image;
}

// Whether two colours are the same but for a rounding step or a few (JPEG).
bool near(QColor a, QColor b, int slack = 3) {
  return qAbs(a.red() - b.red()) <= slack &&
         qAbs(a.green() - b.green()) <= slack &&
         qAbs(a.blue() - b.blue()) <= slack;
}

}  // namespace

class TestTileDecoder : public QObject {
  Q_OBJECT

 private:
  QTemporaryDir dir_;

  QString save(const QImage& image, const QString& name) {
    const QString path = dir_.filePath(name);
    QImageWriter writer(path);
    if (!writer.write(image)) qWarning() << writer.errorString();
    return path;
  }

  // Opens path and waits for opened; returns its generation.
  static int openAndWait(TileDecoder& decoder, const QString& path) {
    QSignalSpy opened(&decoder, &TileDecoder::opened);
    decoder.open(path);
    if (!opened.wait(5000)) return -1;
    return opened.first().at(1).toInt();
  }

  // Requests one tile and returns it once decoded.
  static TileImage decodeOne(TileDecoder& decoder, TileKey key) {
    QSignalSpy decoded(&decoder, &TileDecoder::decoded);
    decoder.request({key});
    if (!decoded.wait(5000)) return {};
    return decoded.first().at(0).value<TileImage>();
  }

 private slots:
  void initTestCase() { QVERIFY(dir_.isValid()); }

  void opensJpegSize() {
    TileDecoder decoder;
    QSignalSpy opened(&decoder, &TileDecoder::opened);
    decoder.open(save(blocks(QSize(3000, 2000)), "plain.jpg"));
    QVERIFY(opened.wait(5000));
    QCOMPARE(opened.first().at(0).toSize(), QSize(3000, 2000));
  }

  void exifRotation() {
    const QString path = dir_.filePath("turned.jpg");
    QImageWriter writer(path);
    writer.setTransformation(QImageIOHandler::TransformationRotate90);
    QVERIFY(writer.write(blocks(QSize(3000, 2000))));
    TileDecoder decoder;
    QSignalSpy opened(&decoder, &TileDecoder::opened);
    decoder.open(path);
    QVERIFY(opened.wait(5000));
    QCOMPARE(opened.first().at(0).toSize(), QSize(2000, 3000));
  }

  void regionTileMatchesCrop() {
    TileDecoder decoder;
    QVERIFY(openAndWait(decoder, save(blocks(QSize(1600, 1200)), "a.png")) >=
            0);
    const TileImage inner = decodeOne(decoder, {0, 1, 1});
    QCOMPARE(inner.image.size(), QSize(512, 512));
    QVERIFY(near(inner.image.pixelColor(256, 256), blockColor(1, 1)));
    const TileImage corner = decodeOne(decoder, {0, 3, 2});
    QCOMPARE(corner.image.size(), QSize(64, 176));
    QVERIFY(near(corner.image.pixelColor(32, 88), blockColor(3, 2)));
  }

  void levelTileIsHalf() {
    TileDecoder decoder;
    QVERIFY(openAndWait(decoder, save(blocks(QSize(1600, 1200)), "b.png")) >=
            0);
    const TileImage tile = decodeOne(decoder, {1, 0, 0});
    QCOMPARE(tile.key.level, 1);
    QCOMPARE(tile.image.size(), QSize(512, 512));
    // Level-1 pixel (300, 300) is level-0 pixel (600, 600): block (1, 1).
    QVERIFY(near(tile.image.pixelColor(300, 300), blockColor(1, 1)));
  }

  void regionTileOfTurnedJpeg_data() {
    QTest::addColumn<int>("turn");
    QTest::addColumn<QSize>("shown");
    QTest::newRow("none") << int{QImageIOHandler::TransformationNone}
                          << QSize(1600, 1200);
    QTest::newRow("mirror") << int{QImageIOHandler::TransformationMirror}
                            << QSize(1600, 1200);
    QTest::newRow("rotate90") << int{QImageIOHandler::TransformationRotate90}
                              << QSize(1200, 1600);
    QTest::newRow("rotate180")
        << int{QImageIOHandler::TransformationRotate180} << QSize(1600, 1200);
    QTest::newRow("rotate270")
        << int{QImageIOHandler::TransformationRotate270} << QSize(1200, 1600);
    QTest::newRow("mirror-rotate90")
        << int{QImageIOHandler::TransformationMirrorAndRotate90}
        << QSize(1200, 1600);
  }

  void regionTileOfTurnedJpeg() {
    // Stored 1600 × 1200 and shown as its EXIF orientation says; every tile,
    // read by region, matches Qt's own reading of the whole picture.
    QFETCH(int, turn);
    QFETCH(QSize, shown);
    const QString path =
        dir_.filePath(QStringLiteral("turned-%1.jpg").arg(turn));
    QImageWriter writer(path);
    writer.setQuality(100);
    writer.setTransformation(QImageIOHandler::Transformations(turn));
    QVERIFY(writer.write(blocks(QSize(1600, 1200))));
    TileDecoder decoder;
    decoder.setMaxLevelBytes(1);  // Only a region read stays at level 0.
    QVERIFY(openAndWait(decoder, path) >= 0);
    QCOMPARE(decoder.finestLevel(), 0);
    // The reference: Qt's own reader, turning the whole picture.
    QImageReader reference(path);
    reference.setAutoTransform(true);
    const QImage whole = reference.read();
    QCOMPARE(whole.size(), shown);
    const TileImage tile = decodeOne(decoder, {0, 0, 1});
    QCOMPARE(tile.key.level, 0);
    QCOMPARE(tile.image.size(), QSize(512, 512));
    // Tile (0, 1) starts at shown (0, 512).
    for (const QPoint p : {QPoint(256, 256), QPoint(100, 100),
                           QPoint(450, 40), QPoint(40, 450)}) {
      QVERIFY2(near(tile.image.pixelColor(p),
                    whole.pixelColor(p + QPoint(0, 512)), 8),
               qPrintable(QStringLiteral("at %1,%2").arg(p.x()).arg(p.y())));
    }
    // Level 1, read scaled by region: its pixel p is shown 2p.
    const TileImage half = decodeOne(decoder, {1, 0, 0});
    QCOMPARE(half.key.level, 1);
    QCOMPARE(half.image.size(), QSize(512, 512));
    for (const QPoint p : {QPoint(100, 300), QPoint(400, 100)}) {
      QVERIFY2(near(half.image.pixelColor(p), whole.pixelColor(p * 2), 8),
               qPrintable(QStringLiteral("at %1,%2").arg(p.x()).arg(p.y())));
    }
  }

  void finestLevelUnderTheCap() {
    TileDecoder decoder;
    decoder.setMaxLevelBytes(4 * 1000 * 1000);
    QVERIFY(openAndWait(decoder, save(blocks(QSize(2000, 2000)), "big.png")) >=
            0);
    // Level 0 is 16 MB, level 1 (1000 × 1000 × 4) fits the cap.
    QCOMPARE(decoder.finestLevel(), 1);
    const TileImage tile = decodeOne(decoder, {0, 0, 0});
    QCOMPARE(tile.key.level, 1);
    QCOMPARE(tile.key.column, 0);
    QCOMPARE(tile.key.row, 0);
    QCOMPARE(tile.image.size(), QSize(512, 512));
  }

  void corruptFileFails() {
    const QString path = dir_.filePath("broken.jpg");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QByteArray junk(100, '\0');
    for (char& c : junk) {
      c = static_cast<char>(QRandomGenerator::global()->bounded(256));
    }
    file.write(junk);
    file.close();
    TileDecoder decoder;
    QSignalSpy opened(&decoder, &TileDecoder::opened);
    QSignalSpy failed(&decoder, &TileDecoder::failed);
    decoder.open(path);
    QVERIFY(failed.wait(5000));
    QCOMPARE(opened.size(), 0);
    QVERIFY(!failed.first().at(0).toString().isEmpty());
  }

  void oldGenerationIsDropped() {
    const QString a = save(blocks(QSize(1600, 1200)), "old.png");
    const QString b = save(blocks(QSize(1024, 1024)), "new.png");
    TileDecoder decoder;
    QSignalSpy opened(&decoder, &TileDecoder::opened);
    QSignalSpy decoded(&decoder, &TileDecoder::decoded);
    decoder.open(a);
    decoder.request({{0, 0, 0}, {0, 1, 0}, {0, 2, 0}, {0, 3, 0}});
    decoder.open(b);
    decoder.request({{0, 0, 0}, {0, 1, 1}});
    QTRY_COMPARE_WITH_TIMEOUT(decoded.size(), 2, 5000);
    // a never opened (its answer came after b was asked for), and every
    // tile is b's.
    QCOMPARE(opened.size(), 1);
    const int generation = opened.first().at(1).toInt();
    QCOMPARE(opened.first().at(0).toSize(), QSize(1024, 1024));
    for (const QList<QVariant>& args : decoded) {
      QCOMPARE(args.at(0).value<TileImage>().generation, generation);
    }
  }
};

QTEST_GUILESS_MAIN(TestTileDecoder)
#include "tst_tiledecoder.moc"

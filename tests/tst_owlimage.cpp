// SPDX-License-Identifier: BSD-3-Clause
// owl::image (owl-stl): pictures decoded by each format's own library, with
// no Qt. Here, the core (orientation, scaling, errors) and the JPEG decoder,
// checked against what Qt's own reader sees in the same files.
#include <QByteArray>
#include <QColor>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QtTest>
#include <cstddef>
#include <cstring>
#include <memory>
#include <span>

#include "owl/image/decoder.h"
#include "owl/image/image.h"
#include "owl/image/orientation.h"
#include "owl/image/scale.h"

namespace image = owl::image;

Q_DECLARE_METATYPE(image::Orientation)
Q_DECLARE_METATYPE(image::Rect)

namespace {

// The colour of 512-px block (column, row) in the test pictures.
QColor blockColor(int column, int row) {
  return {(column * 60 + 20) % 256, (row * 80 + 20) % 256, 128};
}

// A picture whose every 512-px block is painted with its own colour.
QImage blocks(QSize size) {
  QImage picture(size, QImage::Format_RGB32);
  for (int y = 0; y < size.height(); ++y) {
    for (int x = 0; x < size.width(); ++x) {
      picture.setPixelColor(x, y, blockColor(x / 512, y / 512));
    }
  }
  return picture;
}

// jpeg with an APP1 Exif segment right after its SOI, saying orientation:
// QImageWriter turns the pixels instead and writes no EXIF.
QByteArray withExif(const QByteArray& jpeg, image::Orientation orientation) {
  const auto value = static_cast<char>(orientation);
  // TIFF, little-endian: the header, then IFD0 with one SHORT entry, 0x0112.
  const char tiff[] = {'I', 'I', 42, 0, 8, 0, 0, 0,       // header
                       1, 0,                              // one entry
                       0x12, 0x01, 3, 0, 1, 0, 0, 0,      // tag, SHORT, 1
                       value, 0, 0, 0,                    // the value
                       0, 0, 0, 0};                       // no next IFD
  QByteArray app1("Exif", 4);
  app1.append(2, '\0');
  app1.append(tiff, sizeof tiff);
  QByteArray segment("\xFF\xE1", 2);
  const auto length = static_cast<int>(app1.size() + 2);
  segment.append(static_cast<char>(length >> 8));
  segment.append(static_cast<char>(length & 0xFF));
  segment.append(app1);
  return jpeg.left(2) + segment + jpeg.mid(2);
}

// owl::image's pixels as a QImage (a copy).
QImage toQImage(const image::Pixels& pixels) {
  QImage out(pixels.size.width, pixels.size.height,
             QImage::Format_RGBA8888_Premultiplied);
  for (int y = 0; y < pixels.size.height; ++y) {
    std::memcpy(out.scanLine(y), pixels.row(y),
                static_cast<std::size_t>(pixels.size.width) * 4);
  }
  return out;
}

// The largest difference of a channel between two pictures of one size, or
// 999 when the sizes differ.
int worst(const QImage& a, const QImage& b) {
  if (a.size() != b.size()) return 999;
  const QImage x = a.convertToFormat(QImage::Format_RGB32);
  const QImage y = b.convertToFormat(QImage::Format_RGB32);
  int most = 0;
  for (int row = 0; row < x.height(); ++row) {
    for (int column = 0; column < x.width(); ++column) {
      const QColor p = x.pixelColor(column, row);
      const QColor q = y.pixelColor(column, row);
      most = qMax(most, qAbs(p.red() - q.red()));
      most = qMax(most, qAbs(p.green() - q.green()));
      most = qMax(most, qAbs(p.blue() - q.blue()));
    }
  }
  return most;
}

std::span<const std::byte> bytesOf(const QByteArray& data) {
  return std::as_bytes(
      std::span(data.constData(), static_cast<std::size_t>(data.size())));
}

}  // namespace

class TestOwlImage : public QObject {
  Q_OBJECT

 private:
  QTemporaryDir dir_;

  // Writes picture as a quality-100 JPEG turned by o; returns its bytes.
  QByteArray jpeg(const QImage& picture, const QString& name,
                  image::Orientation o = image::Orientation::kNormal) {
    const QString path = dir_.filePath(name);
    QImageWriter writer(path);
    writer.setQuality(100);
    if (!writer.write(picture)) qWarning() << writer.errorString();
    QFile file(path);
    if (!file.open(QIODevice::ReadWrite)) return {};
    QByteArray bytes = file.readAll();
    if (o != image::Orientation::kNormal) {
      bytes = withExif(bytes, o);
      file.seek(0);
      file.write(bytes);
    }
    return bytes;
  }

  // How Qt shows the file at name, its EXIF orientation applied.
  QImage shownByQt(const QString& name) {
    QImageReader reader(dir_.filePath(name));
    reader.setAutoTransform(true);
    return reader.read();
  }

  static void orientations() {
    QTest::addColumn<image::Orientation>("orientation");
    for (int value = 1; value <= 8; ++value) {
      const auto o = static_cast<image::Orientation>(value);
      QTest::addRow("exif %d", value) << o;
    }
  }

 private slots:
  void initTestCase() { QVERIFY(dir_.isValid()); }

  void opensJpeg() {
    const QByteArray file = jpeg(blocks({1600, 1200}), "open.jpg");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    QCOMPARE((*decoder)->size(), (image::Size{1600, 1200}));
    QCOMPARE((*decoder)->format(), std::string_view("jpeg"));
    QVERIFY((*decoder)->regions());
    QCOMPARE((*decoder)->orientation(), image::Orientation::kNormal);
  }

  void orientationFromExif_data() { orientations(); }
  void orientationFromExif() {
    QFETCH(image::Orientation, orientation);
    const QByteArray file =
        jpeg(blocks({1600, 1200}), "exif.jpg", orientation);
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    QCOMPARE((*decoder)->orientation(), orientation);
    const QSize qt = shownByQt("exif.jpg").size();
    QCOMPARE(image::shown((*decoder)->size(), orientation),
             (image::Size{qt.width(), qt.height()}));
  }

  void regionMatchesWhole_data() {
    QTest::addColumn<image::Rect>("region");
    QTest::addRow("corner") << image::Rect{0, 0, 512, 512};
    QTest::addRow("middle") << image::Rect{1024, 512, 512, 512};
    QTest::addRow("edge") << image::Rect{1536, 1024, 64, 176};
  }
  void regionMatchesWhole() {
    QFETCH(image::Rect, region);
    const QByteArray file = jpeg(blocks({1600, 1200}), "region.jpg");
    const QImage whole = shownByQt("region.jpg");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    auto pixels = (*decoder)->read(region, region.size());
    QVERIFY(pixels.has_value());
    QCOMPARE(pixels->size, region.size());
    const QImage want =
        whole.copy(region.x, region.y, region.width, region.height);
    QVERIFY2(worst(toQImage(*pixels), want) <= 2,
             qPrintable(QString::number(worst(toQImage(*pixels), want))));
  }

  void scaledRegion() {
    const QByteArray file = jpeg(blocks({1600, 1200}), "scaled.jpg");
    const QImage whole = shownByQt("scaled.jpg");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    auto pixels = (*decoder)->read({0, 0, 1024, 1024}, {512, 512});
    QVERIFY(pixels.has_value());
    QCOMPARE(pixels->size, (image::Size{512, 512}));
    const QImage want = whole.copy(0, 0, 1024, 1024)
                            .scaled(512, 512, Qt::IgnoreAspectRatio,
                                    Qt::SmoothTransformation);
    const int most = worst(toQImage(*pixels), want);
    QVERIFY2(most <= 6, qPrintable(QString::number(most)));
  }

  void turnedRoundTrip_data() { orientations(); }
  void turnedRoundTrip() {
    QFETCH(image::Orientation, orientation);
    const QByteArray file =
        jpeg(blocks({1600, 1200}), "turned.jpg", orientation);
    const QImage shown = shownByQt("turned.jpg");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    // A rectangle of the picture as shown, over a block corner.
    const image::Rect want{400, 300, 300, 420};
    const image::Rect from = image::stored(want, orientation, (*decoder)->size());
    auto pixels = (*decoder)->read(from, from.size());
    QVERIFY(pixels.has_value());
    const image::Pixels turned = image::turned(std::move(*pixels), orientation);
    QCOMPARE(turned.size, want.size());
    const int most =
        worst(toQImage(turned),
              shown.copy(want.x, want.y, want.width, want.height));
    QVERIFY2(most <= 8, qPrintable(QString::number(most)));
  }

  void downscaleAverages() {
    // Columns alternate between two colours: each 2×2 box averages them.
    image::Pixels in = image::Pixels::make({4, 4});
    const unsigned char a[4] = {0, 100, 200, 255};
    const unsigned char b[4] = {100, 200, 50, 255};
    for (int y = 0; y < 4; ++y) {
      for (int x = 0; x < 4; ++x) {
        std::memcpy(in.row(y) + x * 4, x % 2 == 0 ? a : b, 4);
      }
    }
    const image::Pixels out = image::downscale(in, {2, 2});
    QCOMPARE(out.size, (image::Size{2, 2}));
    for (int y = 0; y < 2; ++y) {
      for (int x = 0; x < 2; ++x) {
        const std::byte* p = out.row(y) + x * 4;
        QCOMPARE(std::to_integer<int>(p[0]), 50);
        QCOMPARE(std::to_integer<int>(p[1]), 150);
        QCOMPARE(std::to_integer<int>(p[2]), 125);
        QCOMPARE(std::to_integer<int>(p[3]), 255);
      }
    }
  }

  void corruptFails() {
    QRandomGenerator random(42);
    QByteArray noise(100, '\0');
    for (char& c : noise) c = static_cast<char>(random.bounded(256));
    noise[0] = '\x00';  // Never a JPEG's (or any format's) first byte.
    auto unknown = image::open(bytesOf(noise));
    QVERIFY(!unknown.has_value());
    QCOMPARE(unknown.error().kind, image::ErrorKind::kUnknownFormat);

    // A JPEG's start, then nothing a JPEG has.
    QByteArray broken("\xFF\xD8\xFF", 3);
    broken.append(QByteArray(200, '\x01'));
    auto corrupt = image::open(bytesOf(broken));
    QVERIFY(!corrupt.has_value());
    QCOMPARE(corrupt.error().kind, image::ErrorKind::kCorrupt);
    QVERIFY(!corrupt.error().message.empty());
  }

  void truncatedJpeg() {
    const QByteArray file = jpeg(blocks({1600, 1200}), "cut.jpg");
    const QByteArray half = file.left(file.size() / 2);
    auto decoder = image::open(bytesOf(half));
    QVERIFY(decoder.has_value());
    // The lower half isn't in the file: an error or some pixels, no crash.
    auto pixels = (*decoder)->read({0, 600, 1600, 600}, {800, 300});
    if (pixels.has_value()) {
      QCOMPARE(pixels->size, (image::Size{800, 300}));
    } else {
      QCOMPARE(pixels.error().kind, image::ErrorKind::kCorrupt);
    }
  }
};

QTEST_GUILESS_MAIN(TestOwlImage)
#include "tst_owlimage.moc"

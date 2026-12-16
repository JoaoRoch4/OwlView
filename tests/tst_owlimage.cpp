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
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>

#include "owl/image/animation.h"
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

// A file of tests/data/images/.
QByteArray fixture(const char* name) {
  QFile file(QStringLiteral(TESTS_DATA_DIR "/images/") +
             QString::fromLatin1(name));
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// The fixtures' picture as Qt reads the PNG: the reference for the others.
QImage fixtureBlocks() {
  return QImage(QStringLiteral(TESTS_DATA_DIR "/images/blocks.png"));
}

// The colour at (x, y) of an opaque frame, as r, g, b.
QColor rgbAt(const image::Pixels& pixels, int x, int y) {
  const std::byte* p = pixels.row(y) + static_cast<std::size_t>(x) * 4;
  return QColor(std::to_integer<int>(p[0]), std::to_integer<int>(p[1]),
                std::to_integer<int>(p[2]));
}

// The alpha of pixels at (x, y).
int alphaAt(const image::Pixels& pixels, int x, int y) {
  return std::to_integer<int>(
      pixels.row(y)[static_cast<std::size_t>(x) * 4 + 3]);
}

// Whether two colours are within slack of each other on every channel.
bool near(const QColor& a, const QColor& b, int slack) {
  return std::abs(a.red() - b.red()) <= slack &&
         std::abs(a.green() - b.green()) <= slack &&
         std::abs(a.blue() - b.blue()) <= slack;
}

// spin.*'s colours (tests/data/images/make.py).
const QColor kRed(220, 30, 30);
const QColor kGreen(30, 200, 30);
const QColor kBlue(30, 30, 220);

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

  // Writes picture with Qt (the format by name's suffix); returns its bytes.
  QByteArray written(const QImage& picture, const QString& name) {
    const QString path = dir_.filePath(name);
    QImageWriter writer(path);
    if (!writer.write(picture)) qWarning() << writer.errorString();
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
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
  // PNG: the same regions as the JPEG, exact (PNG is lossless).
  void pngRegion_data() { regionMatchesWhole_data(); }
  void pngRegion() {
    QFETCH(image::Rect, region);
    const QImage picture = blocks({1600, 1200});
    const QByteArray file = written(picture, "region.png");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    QCOMPARE((*decoder)->format(), std::string_view("png"));
    QVERIFY((*decoder)->regions());
    auto pixels = (*decoder)->read(region, region.size());
    QVERIFY(pixels.has_value());
    QCOMPARE(worst(toQImage(*pixels),
                   picture.copy(region.x, region.y, region.width,
                                region.height)),
             0);
  }

  void pngScaled() {
    const QImage picture = blocks({1600, 1200});
    const QByteArray file = written(picture, "scaled.png");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    // Read below then above the first read: the second starts over.
    for (const image::Rect r : {image::Rect{512, 512, 1024, 512},
                                image::Rect{0, 0, 1024, 1024}}) {
      auto pixels = (*decoder)->read(r, {r.width / 2, r.height / 2});
      QVERIFY(pixels.has_value());
      const QImage want = picture.copy(r.x, r.y, r.width, r.height)
                              .scaled(r.width / 2, r.height / 2,
                                      Qt::IgnoreAspectRatio,
                                      Qt::SmoothTransformation);
      QVERIFY(worst(toQImage(*pixels), want) <= 1);
    }
  }

  void pngAlphaPremultiplied() {
    QImage picture(4, 4, QImage::Format_ARGB32);
    picture.fill(QColor(255, 0, 0, 128));
    const QByteArray file = written(picture, "alpha.png");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    auto pixels = (*decoder)->read({0, 0, 4, 4}, {4, 4});
    QVERIFY(pixels.has_value());
    const std::byte* p = pixels->row(2) + 8;
    QCOMPARE(std::to_integer<int>(p[0]), 128);
    QCOMPARE(std::to_integer<int>(p[1]), 0);
    QCOMPARE(std::to_integer<int>(p[2]), 0);
    QCOMPARE(std::to_integer<int>(p[3]), 128);
  }

  // Review Focus 1: a huge PNG is read in bands, never whole.
  void pngBandsBounded() {
    constexpr int kSide = 8000;
    QByteArray file;
    {
      QImage picture(kSide, kSide, QImage::Format_Grayscale8);
      for (int y = 0; y < kSide; ++y) {
        std::memset(picture.scanLine(y), (y / 512) * 15, kSide);
      }
      const QString path = dir_.filePath("huge.png");
      QImageWriter writer(path);
      writer.setCompression(1);
      QVERIFY(writer.write(picture));
      QFile saved(path);
      QVERIFY(saved.open(QIODevice::ReadOnly));
      file = saved.readAll();
    }
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    QCOMPARE((*decoder)->size(), (image::Size{kSide, kSide}));
    for (int top = 0; top < kSide; top += 512) {
      const int height = std::min(512, kSide - top);
      auto band = (*decoder)->read({0, top, kSide, height},
                                   {kSide / 8, height / 8});
      QVERIFY(band.has_value());
      const int grey = (top / 512) * 15;
      QCOMPARE(std::to_integer<int>(band->row(0)[0]), grey);
    }
    QVERIFY2((*decoder)->peakBytes() < std::size_t{kSide} * 4 * 1100,
             qPrintable(QString::number((*decoder)->peakBytes())));
  }

  void pngInterlaced() {
    const QByteArray file = fixture("blocks-interlaced.png");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    QVERIFY(!(*decoder)->regions());
    const image::Rect r{100, 150, 300, 200};
    auto pixels = (*decoder)->read(r, r.size());
    QVERIFY(pixels.has_value());
    QCOMPARE(worst(toQImage(*pixels),
                   fixtureBlocks().copy(r.x, r.y, r.width, r.height)),
             0);
  }

  void pngOrientation() {
    const QByteArray file = fixture("blocks-exif6.png");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    QCOMPARE((*decoder)->orientation(), image::Orientation::kRotate90);
  }

  void webpRegionScaled() {
    const QByteArray file = fixture("blocks.webp");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    QCOMPARE((*decoder)->size(), (image::Size{640, 480}));
    const image::Rect r{160, 160, 320, 320};
    auto pixels = (*decoder)->read(r, {160, 160});
    QVERIFY(pixels.has_value());
    const QImage want = fixtureBlocks()
                            .copy(r.x, r.y, r.width, r.height)
                            .scaled(160, 160, Qt::IgnoreAspectRatio,
                                    Qt::SmoothTransformation);
    const int most = worst(toQImage(*pixels), want);
    QVERIFY2(most <= 4, qPrintable(QString::number(most)));
  }

  // The formats read whole: AVIF (lossy), JPEG XL (lossless).
  void wholeFormats_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("format");
    QTest::addColumn<int>("slack");
    QTest::addRow("avif") << "blocks.avif" << "avif" << 12;
    QTest::addRow("jxl") << "blocks.jxl" << "jxl" << 1;
  }
  void wholeFormats() {
    QFETCH(QString, name);
    QFETCH(QString, format);
    QFETCH(int, slack);
    const QByteArray file = fixture(name.toLatin1().constData());
    auto decoder = image::open(bytesOf(file));
    QVERIFY2(decoder.has_value(),
             decoder.has_value() ? "" : decoder.error().message.c_str());
    QCOMPARE(QString::fromLatin1((*decoder)->format()), format);
    QVERIFY(!(*decoder)->regions());
    QCOMPARE((*decoder)->size(), (image::Size{640, 480}));
    const image::Rect r{80, 80, 400, 300};
    auto pixels = (*decoder)->read(r, r.size());
    QVERIFY(pixels.has_value());
    const int most = worst(toQImage(*pixels),
                           fixtureBlocks().copy(r.x, r.y, r.width, r.height));
    QVERIFY2(most <= slack, qPrintable(QString::number(most)));
  }

  // Each format is known by its bytes, whatever the file is called.
  void formatsBySniff() {
    const struct {
      const char* name;
      std::string_view format;
    } kFiles[] = {{"blocks.png", "png"},
                  {"blocks.webp", "webp"},
                  {"blocks.avif", "avif"},
                  {"blocks.jxl", "jxl"}};
    for (const auto& f : kFiles) {
      const QByteArray file = fixture(f.name);
      auto decoder = image::open(bytesOf(file));
      QVERIFY2(decoder.has_value(), f.name);
      QCOMPARE((*decoder)->format(), f.format);
    }
  }

  // A TIFF with no camera in it: LibRaw has nothing to read.
  void tiffWithoutCamera() {
    const char tiff[] = {'I', 'I', 42, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    auto decoder = image::open(bytesOf(QByteArray(tiff, sizeof tiff)));
    QVERIFY(!decoder.has_value());
    QVERIFY(decoder.error().kind == image::ErrorKind::kUnsupported ||
            decoder.error().kind == image::ErrorKind::kCorrupt);
  }
  void spin_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("slack");
    QTest::addRow("gif") << "spin.gif" << 0;
    QTest::addRow("webp") << "spin.webp" << 0;
    QTest::addRow("avif") << "spin.avif" << 4;
  }
  // Three frames of 100 ms, the second laid over the first (GIF and WebP
  // store only its green corner).
  void spin() {
    QFETCH(QString, name);
    QFETCH(int, slack);
    const QByteArray file = fixture(name.toLatin1().constData());
    QVERIFY(image::animated(bytesOf(file)));
    auto animation = image::openAnimation(bytesOf(file));
    QVERIFY2(animation.has_value(),
             animation.has_value() ? "" : animation.error().message.c_str());
    QCOMPARE((*animation)->size(), (image::Size{64, 64}));
    QCOMPARE((*animation)->frameCount(), 3);
    QCOMPARE((*animation)->loops(), 0);
    const QColor corner[] = {kRed, kGreen, kBlue};
    const QColor middle[] = {kRed, kRed, kBlue};
    for (int i = 0; i < 3; ++i) {
      auto frame = (*animation)->next();
      QVERIFY(frame.has_value());
      QCOMPARE(frame->duration, std::chrono::milliseconds(100));
      QCOMPARE(frame->pixels.size, (image::Size{64, 64}));
      QVERIFY2(near(rgbAt(frame->pixels, 10, 10), corner[i], slack),
               qPrintable(QStringLiteral("frame %1 corner").arg(i)));
      QVERIFY2(near(rgbAt(frame->pixels, 50, 50), middle[i], slack),
               qPrintable(QStringLiteral("frame %1 middle").arg(i)));
    }
  }

  // After the last frame comes the first again; rewind() starts over.
  void wrapsAround() {
    const QByteArray file = fixture("spin.gif");
    auto animation = image::openAnimation(bytesOf(file));
    QVERIFY(animation.has_value());
    for (int i = 0; i < 3; ++i) QVERIFY((*animation)->next().has_value());
    auto again = (*animation)->next();
    QVERIFY(again.has_value());
    QCOMPARE(rgbAt(again->pixels, 10, 10), kRed);
    QVERIFY((*animation)->next().has_value());
    (*animation)->rewind();
    auto first = (*animation)->next();
    QVERIFY(first.has_value());
    QCOMPARE(rgbAt(first->pixels, 10, 10), kRed);
  }

  // A still picture is no animation, a one-frame GIF included.
  void stillIsNotAnimated() {
    for (const char* name : {"blocks.png", "blocks.webp", "blocks.avif",
                             "blocks.jxl", "still.gif"}) {
      const QByteArray file = fixture(name);
      QVERIFY2(!image::animated(bytesOf(file)), name);
      auto animation = image::openAnimation(bytesOf(file));
      QVERIFY2(!animation.has_value(), name);
      QCOMPARE(animation.error().kind, image::ErrorKind::kUnsupported);
    }
  }

  // A still GIF opens like any other picture.
  void gifStill() {
    const QByteArray file = fixture("still.gif");
    auto decoder = image::open(bytesOf(file));
    QVERIFY2(decoder.has_value(),
             decoder.has_value() ? "" : decoder.error().message.c_str());
    QCOMPARE((*decoder)->format(), std::string_view("gif"));
    QCOMPARE((*decoder)->size(), (image::Size{64, 64}));
    auto pixels = (*decoder)->read({16, 16, 32, 32}, {16, 16});
    QVERIFY(pixels.has_value());
    QCOMPARE(pixels->size, (image::Size{16, 16}));
    QCOMPARE(rgbAt(*pixels, 8, 8), kRed);
  }

  // A GIF is known by its bytes, the animated one too (its first frame).
  void gifBySniff() {
    const QByteArray file = fixture("spin.gif");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    QCOMPARE((*decoder)->format(), std::string_view("gif"));
    auto pixels = (*decoder)->read({0, 0, 64, 64}, {64, 64});
    QVERIFY(pixels.has_value());
    QCOMPARE(rgbAt(*pixels, 10, 10), kRed);
  }

  // A delay of 0 ms is shown at 100 ms, as browsers do.
  void zeroDelay() {
    const QByteArray file = fixture("zero.gif");
    auto animation = image::openAnimation(bytesOf(file));
    QVERIFY(animation.has_value());
    QCOMPARE((*animation)->frameCount(), 2);
    auto frame = (*animation)->next();
    QVERIFY(frame.has_value());
    QCOMPARE(frame->duration, std::chrono::milliseconds(100));
  }

  // A frame whose disposal is "background" leaves its rectangle cleared to
  // transparent (as browsers do); "previous" puts back what was under it.
  // The third frame's transparent half shows what's below.
  void gifDisposal_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("cleared");
    QTest::addRow("background") << "dispose-background.gif" << true;
    QTest::addRow("previous") << "dispose-previous.gif" << false;
  }
  void gifDisposal() {
    QFETCH(QString, name);
    QFETCH(bool, cleared);
    const QByteArray file = fixture(name.toLatin1().constData());
    auto animation = image::openAnimation(bytesOf(file));
    QVERIFY(animation.has_value());
    QCOMPARE((*animation)->frameCount(), 3);
    QVERIFY((*animation)->next().has_value());
    auto second = (*animation)->next();
    QVERIFY(second.has_value());
    QCOMPARE(rgbAt(second->pixels, 10, 10), kGreen);
    auto third = (*animation)->next();
    QVERIFY(third.has_value());
    if (cleared) {
      QCOMPARE(alphaAt(third->pixels, 10, 10), 0);
    } else {
      QCOMPARE(rgbAt(third->pixels, 10, 10), kRed);
    }
    QCOMPARE(rgbAt(third->pixels, 40, 40), kRed);   // its transparent half
    QCOMPARE(rgbAt(third->pixels, 50, 50), kBlue);  // its opaque half
    QCOMPARE(rgbAt(third->pixels, 50, 10), kRed);
    // Played again, the first frame is whole: nothing cleared is left.
    auto again = (*animation)->next();
    QVERIFY(again.has_value());
    QCOMPARE(rgbAt(again->pixels, 10, 10), kRed);
    QCOMPARE(alphaAt(again->pixels, 10, 10), 255);
  }

  // An interlaced GIF's rows come in four passes; each lands on its own row.
  void gifInterlaced() {
    const QByteArray file = fixture("interlaced.gif");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    auto pixels = (*decoder)->read({0, 0, 16, 16}, {16, 16});
    QVERIFY2(pixels.has_value(),
             pixels.has_value() ? "" : pixels.error().message.c_str());
    for (int y = 0; y < 16; ++y) {
      QVERIFY2(rgbAt(*pixels, 3, y) == (y < 8 ? kRed : kBlue),
               qPrintable(QStringLiteral("row %1").arg(y)));
    }
  }

  // A GIF cut short (a download that stopped) plays the frames that came
  // whole, and its first frame shows, as browsers do.
  void gifCutShort() {
    const QByteArray file = fixture("dispose-background.gif");
    const QByteArray cut = file.left(file.size() - 6);  // inside frame 3
    QVERIFY(image::animated(bytesOf(cut)));
    auto animation = image::openAnimation(bytesOf(cut));
    QVERIFY2(animation.has_value(),
             animation.has_value() ? "" : animation.error().message.c_str());
    QCOMPARE((*animation)->frameCount(), 2);
    const QColor corner[] = {kRed, kGreen, kRed};
    for (const QColor& color : corner) {
      auto frame = (*animation)->next();
      QVERIFY(frame.has_value());
      QCOMPARE(rgbAt(frame->pixels, 10, 10), color);
    }
    auto decoder = image::open(bytesOf(cut));
    QVERIFY(decoder.has_value());
    auto pixels = (*decoder)->read({0, 0, 64, 64}, {64, 64});
    QVERIFY(pixels.has_value());
    QCOMPARE(rgbAt(*pixels, 10, 10), kRed);
  }

  // Cut inside its first frame, a GIF shows the rows that came, the rest
  // transparent; with one frame begun it's no animation.
  void gifCutInFirstFrame() {
    const QByteArray cut = fixture("dispose-background.gif").left(400);
    QVERIFY(!image::animated(bytesOf(cut)));
    auto decoder = image::open(bytesOf(cut));
    QVERIFY(decoder.has_value());
    auto pixels = (*decoder)->read({0, 0, 64, 64}, {64, 64});
    QVERIFY2(pixels.has_value(),
             pixels.has_value() ? "" : pixels.error().message.c_str());
    QCOMPARE(rgbAt(*pixels, 10, 0), kRed);
    QCOMPARE(alphaAt(*pixels, 10, 63), 0);
  }

  // An SVG drawn whole: each square's colour in its middle.
  void svgWhole() {
    const QByteArray file = fixture("quads.svg");
    auto decoder = image::open(bytesOf(file));
    QVERIFY2(decoder.has_value(),
             decoder.has_value() ? "" : decoder.error().message.c_str());
    QCOMPARE((*decoder)->format(), std::string_view("svg"));
    QVERIFY((*decoder)->regions());
    QCOMPARE((*decoder)->size(), (image::Size{100, 100}));
    auto pixels = (*decoder)->read({0, 0, 100, 100}, {100, 100});
    QVERIFY(pixels.has_value());
    QVERIFY(near(rgbAt(*pixels, 25, 25), QColor(20, 20, 128), 1));
    QVERIFY(near(rgbAt(*pixels, 75, 25), QColor(80, 20, 128), 1));
    QVERIFY(near(rgbAt(*pixels, 25, 75), QColor(20, 100, 128), 1));
    QCOMPARE(alphaAt(*pixels, 25, 25), 255);
  }

  // A region drawn at ten times its size is drawn there, not enlarged: the
  // edge between two squares stays one pixel sharp.
  void svgRegionSharp() {
    const QByteArray file = fixture("quads.svg");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    auto pixels = (*decoder)->read({40, 40, 20, 20}, {200, 200});
    QVERIFY(pixels.has_value());
    QCOMPARE(pixels->size, (image::Size{200, 200}));
    QVERIFY(near(rgbAt(*pixels, 99, 50), QColor(20, 20, 128), 1));
    QVERIFY(near(rgbAt(*pixels, 100, 50), QColor(80, 20, 128), 1));
    QVERIFY(near(rgbAt(*pixels, 50, 99), QColor(20, 20, 128), 1));
    QVERIFY(near(rgbAt(*pixels, 50, 100), QColor(20, 100, 128), 1));
  }

  // The gradient square changes colour from its left to its right.
  void svgGradient() {
    const QByteArray file = fixture("quads.svg");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(decoder.has_value());
    auto pixels = (*decoder)->read({50, 50, 50, 50}, {50, 50});
    QVERIFY(pixels.has_value());
    const QColor left = rgbAt(*pixels, 1, 25);
    const QColor right = rgbAt(*pixels, 48, 25);
    QVERIFY(near(left, QColor(80, 100, 128), 8));
    QVERIFY(near(right, QColor(240, 240, 240), 8));
    QVERIFY(rgbAt(*pixels, 25, 25).red() > left.red());
    QVERIFY(rgbAt(*pixels, 25, 25).red() < right.red());
  }

  // An SVG with SMIL or CSS animation is told apart without drawing it.
  void svgAnimated() {
    QVERIFY(image::svgAnimated(bytesOf(fixture("spin.svg"))));
    QVERIFY(!image::svgAnimated(bytesOf(fixture("quads.svg"))));
    QVERIFY(!image::svgAnimated(bytesOf(fixture("blocks.png"))));
    const QByteArray css(
        "<svg xmlns='http://www.w3.org/2000/svg' width='8' height='8'>"
        "<style>@keyframes x { to { opacity: 0 } }</style></svg>");
    QVERIFY(image::svgAnimated(bytesOf(css)));
  }

  // An SVG is known by its root, after a BOM, the XML declaration, comments
  // and a DOCTYPE; its size comes from the viewBox when it has no width.
  void svgBySniff() {
    const QByteArray file = fixture("spin.svg");
    auto decoder = image::open(bytesOf(file));
    QVERIFY2(decoder.has_value(),
             decoder.has_value() ? "" : decoder.error().message.c_str());
    QCOMPARE((*decoder)->format(), std::string_view("svg"));
    QCOMPARE((*decoder)->size(), (image::Size{64, 64}));
    const QByteArray doctype(
        "\xEF\xBB\xBF<?xml version='1.0'?>\n<!-- a -->\n"
        "<!DOCTYPE svg PUBLIC '-//W3C//DTD SVG 1.1//EN' 'x.dtd'>\n"
        "<svg xmlns='http://www.w3.org/2000/svg' width='10' height='20'/>");
    auto sniffed = image::open(bytesOf(doctype));
    QVERIFY2(sniffed.has_value(),
             sniffed.has_value() ? "" : sniffed.error().message.c_str());
    QCOMPARE((*sniffed)->size(), (image::Size{10, 20}));
    // Some other XML is no picture.
    const QByteArray other("<?xml version='1.0'?><html/>");
    auto html = image::open(bytesOf(other));
    QVERIFY(!html.has_value());
    QCOMPARE(html.error().kind, image::ErrorKind::kUnknownFormat);
  }

  // An SVG with no size at all can't be drawn at one.
  void svgWithoutSize() {
    const QByteArray file("<svg xmlns='http://www.w3.org/2000/svg'/>");
    auto decoder = image::open(bytesOf(file));
    QVERIFY(!decoder.has_value());
    QCOMPARE(decoder.error().kind, image::ErrorKind::kCorrupt);
  }
};

QTEST_GUILESS_MAIN(TestOwlImage)
#include "tst_owlimage.moc"

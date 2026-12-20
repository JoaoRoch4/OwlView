// SPDX-License-Identifier: BSD-3-Clause
// owl::texture (owl-stl): the thumbnails' file, KTX2 with UASTC, RDO and
// zstd (KtxImg), its levels transcoded to ASTC 4x4 (the GPU's) or RGBA8 (the
// fallback) (KtxTex), the GPU's format (owl::GlCompression) and the one way
// in for any picture (owl::decode). Pictures are made here: no fixture.
#include <QBuffer>
#include <QImage>
#include <QtTest>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "owl/image/image.h"
#include "owl/texture/decode.h"
#include "owl/texture/glcompression.h"
#include "owl/texture/texture.h"

namespace image = owl::image;
namespace texture = owl::texture;

namespace {

// A photo-like picture: smooth gradients with soft round shapes and a little
// fixed grain, so the encoder sees detail but nothing a camera wouldn't make.
image::Pixels photo(image::Size size) {
  auto pixels = image::Pixels::make(size);
  std::uint32_t grain = 12345;
  for (int y = 0; y < size.height; ++y) {
    std::byte* row = pixels.row(y);
    for (int x = 0; x < size.width; ++x) {
      const double u = static_cast<double>(x) / std::max(1, size.width - 1);
      const double v = static_cast<double>(y) / std::max(1, size.height - 1);
      const double blob = std::exp(
          -(((u - 0.35) * (u - 0.35)) + ((v - 0.4) * (v - 0.4))) * 12.0);
      grain = grain * 1664525U +
              1013904223U;  // A fixed LCG: the same picture every run.
      const double noise =
          static_cast<double>(grain >> 28U) - 7.5;  // -7.5 .. 7.5
      const auto channel = [noise](double value) {
        return std::byte{static_cast<std::uint8_t>(
            std::clamp(value + noise * 0.4, 0.0, 255.0))};
      };
      std::byte* pixel = row + static_cast<std::ptrdiff_t>(x) * 4;
      pixel[0] = channel(40 + 180 * u + 30 * blob);
      pixel[1] = channel(60 + 120 * v + 70 * blob);
      pixel[2] = channel(200 - 150 * u * v);
      pixel[3] = std::byte{255};
    }
  }
  return pixels;
}

// The peak signal-to-noise ratio of an RGBA8 level against the picture it
// came from, over the colour channels.
double psnr(const image::Pixels& original, const texture::Level& level) {
  double squared = 0;
  for (int y = 0; y < original.size.height; ++y) {
    const std::byte* row = original.row(y);
    for (int x = 0; x < original.size.width * 4; ++x) {
      if (x % 4 == 3) continue;
      const auto at = static_cast<std::size_t>(y) * level.width * 4 +
                      static_cast<std::size_t>(x);
      const double difference =
          std::to_integer<int>(row[x]) - std::to_integer<int>(level.bytes[at]);
      squared += difference * difference;
    }
  }
  const double mean = squared / (static_cast<double>(original.size.width) *
                                 original.size.height * 3);
  return mean == 0 ? 99 : 10 * std::log10(255.0 * 255.0 / mean);
}

std::vector<std::pair<std::uint32_t, std::uint32_t>> sizesOf(
    const texture::KtxTex& made) {
  std::vector<std::pair<std::uint32_t, std::uint32_t>> sizes;
  for (const auto& level : made.levels())
    sizes.emplace_back(level.width, level.height);
  return sizes;
}

// The KTX2 file of picture, or a failed test.
texture::KtxImg encoded(const image::Pixels& picture) {
  auto file = texture::KtxImg::encode(picture);
  if (!file) qFatal("encode: %s", file.error().message.c_str());
  return std::move(*file);
}

// picture as a PNG file, by Qt's writer: a picture that isn't KTX2.
std::vector<std::byte> png(const image::Pixels& picture) {
  const QImage view(std::bit_cast<const uchar*>(picture.data.get()),
                    picture.size.width, picture.size.height,
                    static_cast<qsizetype>(picture.stride),
                    QImage::Format_RGBA8888_Premultiplied);
  QByteArray bytes;
  QBuffer buffer(&bytes);
  buffer.open(QIODevice::WriteOnly);
  view.save(&buffer, "PNG");
  const auto span = std::as_bytes(
      std::span{bytes.constData(), static_cast<std::size_t>(bytes.size())});
  return {span.begin(), span.end()};
}

}  // namespace

class TestOwlTexture : public QObject {
  Q_OBJECT

 private slots:
  void roundTripIsSharp() {
    const auto original = photo({256, 192});
    const auto back = encoded(original).transcode(texture::Gpu::kRgba8, 256);
    QVERIFY2(back.has_value(), back ? "" : back.error().message.c_str());
    QCOMPARE(back->format(), texture::Gpu::kRgba8);
    QCOMPARE(back->width(), 256U);
    QCOMPARE(back->height(), 192U);
    const double decibels = psnr(original, back->levels().front());
    QVERIFY2(decibels >= 40,
             qPrintable(QStringLiteral("PSNR %1 dB").arg(decibels)));
  }

  void fileIsSmall() {
    // The whole pyramid, per base pixel: RGBA8 would be 42.7 bits (the old
    // BMP pages), raw UASTC 10.7. Measured here (2026-12-20) at the default
    // RDO: 5.8, with the grain; the design's 2-3 was an estimate.
    const auto file = encoded(photo({256, 192}));
    const double bits =
        static_cast<double>(file.bytes().size()) * 8 / (256.0 * 192.0);
    QVERIFY2(bits < 6, qPrintable(QStringLiteral("%1 bits a pixel").arg(bits)));
  }

  // The encoder's threads (owl 0.20.0; the user, 2026-12-20: "mais
  // threads"): the basisu splits each level's blocks among them, and the
  // file stays as sharp, and within a tenth of the size it has with one.
  void threadsKeepTheQuality_data() {
    QTest::addColumn<int>("threads");
    QTest::newRow("four") << 4;
    QTest::newRow("half the cores") << 0;
  }

  void threadsKeepTheQuality() {
    QFETCH(int, threads);
    const auto original = photo({256, 192});
    const auto one = texture::KtxImg::encode(original, {.threads = 1});
    QVERIFY2(one.has_value(), one ? "" : one.error().message.c_str());
    const auto file = texture::KtxImg::encode(original, {.threads = threads});
    QVERIFY2(file.has_value(), file ? "" : file.error().message.c_str());
    const auto bytes = static_cast<double>(file->bytes().size());
    const auto alone = static_cast<double>(one->bytes().size());
    QVERIFY2(bytes <= alone * 1.1,
             qPrintable(QStringLiteral("%1 bytes, %2 with one thread")
                            .arg(bytes)
                            .arg(alone)));
    const auto back = file->transcode(texture::Gpu::kRgba8, 256);
    QVERIFY2(back.has_value(), back ? "" : back.error().message.c_str());
    const double decibels = psnr(original, back->levels().front());
    QVERIFY2(decibels >= 40,
             qPrintable(QStringLiteral("PSNR %1 dB").arg(decibels)));
  }

  void sizeComesFromTheHeader() {
    const auto file = encoded(photo({333, 77}));
    QCOMPARE(file.size(), (image::Size{333, 77}));
    // The same bytes read back, as from the disk.
    const auto again =
        texture::KtxImg::read({file.bytes().begin(), file.bytes().end()});
    QVERIFY(again.has_value());
    QCOMPARE(again->size(), (image::Size{333, 77}));
  }

  void pyramidIsWhole() {
    const auto made =
        encoded(photo({333, 77})).transcode(texture::Gpu::kRgba8, 333);
    QVERIFY(made.has_value());
    const std::vector<std::pair<std::uint32_t, std::uint32_t>> want{
        {333, 77}, {166, 38}, {83, 19}, {41, 9}, {20, 4},
        {10, 2},   {5, 1},    {2, 1},   {1, 1}};
    QCOMPARE(sizesOf(*made), want);
  }

  void transcodeStartsAtTheLevelThatCovers() {
    const auto file = encoded(photo({640, 480}));
    const auto smaller = file.transcode(texture::Gpu::kRgba8, 300);
    QVERIFY(smaller.has_value());
    QCOMPARE(sizesOf(*smaller).front(),
             (std::pair<std::uint32_t, std::uint32_t>{320, 240}));
    QCOMPARE(sizesOf(*smaller).back(),
             (std::pair<std::uint32_t, std::uint32_t>{1, 1}));
    // Nothing is enlarged: past the base, the base.
    const auto larger = file.transcode(texture::Gpu::kRgba8, 641);
    QVERIFY(larger.has_value());
    QCOMPARE(sizesOf(*larger).front(),
             (std::pair<std::uint32_t, std::uint32_t>{640, 480}));
  }

  void astcLevelsHaveBlockBytes() {
    const auto made =
        encoded(photo({333, 77})).transcode(texture::Gpu::kAstc4x4, 333);
    QVERIFY(made.has_value());
    QCOMPARE(made->format(), texture::Gpu::kAstc4x4);
    QCOMPARE(made->levels().size(), std::size_t{9});
    std::size_t total = 0;
    for (const auto& level : made->levels()) {
      const std::size_t blocks =
          std::size_t{(level.width + 3) / 4} * ((level.height + 3) / 4);
      QCOMPARE(level.bytes.size(), blocks * 16);
      total += level.bytes.size();
    }
    QCOMPARE(made->byteCount(), total);
  }

  void onePixel() {
    const auto made =
        encoded(photo({1, 1})).transcode(texture::Gpu::kAstc4x4, 1);
    QVERIFY(made.has_value());
    QCOMPARE(sizesOf(*made),
             (std::vector<std::pair<std::uint32_t, std::uint32_t>>{{1, 1}}));
    QCOMPARE(made->levels().front().bytes.size(), std::size_t{16});
  }

  void garbageIsAnError() {
    std::vector<std::byte> noise(4096);
    std::uint32_t state = 99;
    for (auto& b : noise) {
      state = state * 1664525U + 1013904223U;
      b = std::byte{static_cast<std::uint8_t>(state >> 24U)};
    }
    const auto read = texture::KtxImg::read(noise);
    QVERIFY(!read.has_value());
    QCOMPARE(read.error().kind, texture::ErrorKind::kNotKtx2);
    QVERIFY(!texture::KtxImg::read({}).has_value());

    // A file cut in half (the app died while writing it): the header reads,
    // the levels don't.
    const auto file = encoded(photo({128, 96}));
    const auto half = file.bytes().first(file.bytes().size() / 2);
    const auto cut = texture::KtxImg::read({half.begin(), half.end()});
    QVERIFY(!cut.has_value() ||
            !cut->transcode(texture::Gpu::kAstc4x4, 128).has_value());
  }

  void ktx2IsKnownByItsBytes() {
    QVERIFY(texture::KtxImg::looksLike(encoded(photo({8, 8})).bytes()));
    QVERIFY(!texture::KtxImg::looksLike(png(photo({8, 8}))));
    QVERIFY(!texture::KtxImg::looksLike({}));
  }

  void glCompressionWithoutGlIsRgba() {
    // No vkg::init here (the offscreen tests): nothing to ask, so RGBA8.
    QCOMPARE(owl::GlCompression::current().format(), texture::Gpu::kRgba8);
  }

  void glCompressionFormats() {
    const owl::GlCompression astc{texture::Gpu::kAstc4x4};
    QVERIFY(astc.compressed());
    QCOMPARE(astc.internalFormat(), 0x93B0U);  // GL_COMPRESSED_RGBA_ASTC_4x4
    QCOMPARE(astc.levelBytes(333, 77), std::size_t{84} * 20 * 16);
    QCOMPARE(astc.levelBytes(1, 1), std::size_t{16});
    const owl::GlCompression rgba{texture::Gpu::kRgba8};
    QVERIFY(!rgba.compressed());
    QCOMPARE(rgba.internalFormat(), 0x8058U);  // GL_RGBA8
    QCOMPARE(rgba.levelBytes(2, 2), std::size_t{16});
  }

  void decodeTranscodesAKtx2() {
    const auto file = encoded(photo({128, 96}));
    const auto made = owl::decode(file.bytes(), 64,
                                  owl::GlCompression{texture::Gpu::kAstc4x4});
    QVERIFY2(made.has_value(), made ? "" : made.error().message.c_str());
    QCOMPARE(made->format(), texture::Gpu::kAstc4x4);
    QCOMPARE(sizesOf(*made).front(),
             (std::pair<std::uint32_t, std::uint32_t>{64, 48}));
  }

  void decodeReadsAnyPictureAsRgbaLevels() {
    // A PNG: owl::image decodes it at the side asked, and the pyramid follows;
    // RGBA8 even where the GPU has ASTC (encoding it there would be slow).
    const auto made = owl::decode(png(photo({256, 192})), 100,
                                  owl::GlCompression{texture::Gpu::kAstc4x4});
    QVERIFY2(made.has_value(), made ? "" : made.error().message.c_str());
    QCOMPARE(made->format(), texture::Gpu::kRgba8);
    QCOMPARE(sizesOf(*made).front(),
             (std::pair<std::uint32_t, std::uint32_t>{100, 75}));
    QCOMPARE(sizesOf(*made).back(),
             (std::pair<std::uint32_t, std::uint32_t>{1, 1}));
    // Never enlarged.
    const auto whole = owl::decode(png(photo({40, 30})), 400,
                                   owl::GlCompression{texture::Gpu::kRgba8});
    QVERIFY(whole.has_value());
    QCOMPARE(sizesOf(*whole).front(),
             (std::pair<std::uint32_t, std::uint32_t>{40, 30}));
  }

  void decodeRefusesWhatIsNoPicture() {
    const std::vector<std::byte> text(64, std::byte{'a'});
    const auto made =
        owl::decode(text, 64, owl::GlCompression{texture::Gpu::kRgba8});
    QVERIFY(!made.has_value());
    QCOMPARE(made.error().kind, texture::ErrorKind::kPicture);
  }

  void emptyPictureIsRefused() {
    const auto none = texture::KtxImg::encode(image::Pixels{});
    QVERIFY(!none.has_value());
    QCOMPARE(none.error().kind, texture::ErrorKind::kEmpty);
  }
};

QTEST_GUILESS_MAIN(TestOwlTexture)
#include "tst_owltexture.moc"

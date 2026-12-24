// SPDX-License-Identifier: BSD-3-Clause
// owl::texture (owl-stl): the thumbnails' file, KTX2 with UASTC, RDO and
// zstd (KtxImg), its levels transcoded to ASTC 4x4 (the GPU's) or RGBA8 (the
// fallback) (KtxTex), the GPU's format (owl::GlCompression) and the one way
// in for any picture (owl::decode). Pictures are made here: no fixture.
#include <QBuffer>
#include <QElapsedTimer>
#include <QImage>
#include <QtTest>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <thread>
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

// One ASTC 4x4 void-extent block: the whole block the color (r, g, b, a), as
// the GPU's encoder writes a flat block (its color in 16 bits a channel).
std::vector<std::byte> flatBlock(std::uint8_t r, std::uint8_t g, std::uint8_t b,
                                 std::uint8_t a) {
  const std::array<std::uint32_t, 4> words{0xFFFFFDFCU, 0xFFFFFFFFU,
                                           (r * 257U) | ((g * 257U) << 16),
                                           (b * 257U) | ((a * 257U) << 16)};
  std::vector<std::byte> block(16);
  std::memcpy(block.data(), words.data(), block.size());
  return block;
}

// A level of blocks x rows flat blocks, each the color of its place.
texture::Level flatLevel(std::uint32_t width, std::uint32_t height) {
  texture::Level level{.width = width, .height = height, .bytes = {}};
  for (std::uint32_t row = 0; row < (height + 3) / 4; ++row) {
    for (std::uint32_t column = 0; column < (width + 3) / 4; ++column) {
      const auto block =
          flatBlock(static_cast<std::uint8_t>(column * 100),
                    static_cast<std::uint8_t>(row * 100), 50, 255);
      level.bytes.insert(level.bytes.end(), block.begin(), block.end());
    }
  }
  return level;
}

// texture stored, read back from its bytes, and transcoded to format.
texture::KtxTexResult storedAs(const texture::KtxTex& texture,
                               texture::Gpu format) {
  auto file = texture::KtxImg::store(texture);
  if (!file) return std::unexpected(file.error());
  const std::span<const std::byte> bytes = file->bytes();
  auto read = texture::KtxImg::read(std::vector(bytes.begin(), bytes.end()));
  if (!read) return std::unexpected(read.error());
  return read->transcode(format, 0);
}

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

  // The GPU encoder's pages (2026-12-20: "usar as threads da gpu com o
  // opengl para o transcode"): ASTC levels stored as they are, sent to an
  // ASTC GPU as they are, and decoded by astcenc for any other.
  void storedAstcComesBackAsItWent() {
    std::vector<texture::Level> levels;
    for (std::uint32_t side : {8U, 4U, 2U, 1U}) {
      levels.push_back(flatLevel(side, side));
    }
    const texture::KtxTex made(texture::Gpu::kAstc4x4, levels);
    const auto astc = storedAs(made, texture::Gpu::kAstc4x4);
    QVERIFY2(astc.has_value(), astc ? "" : astc.error().message.c_str());
    QCOMPARE(astc->format(), texture::Gpu::kAstc4x4);
    QCOMPARE(astc->levels().size(), std::size_t{4});
    QVERIFY(astc->levels().front().bytes == levels.front().bytes);

    const auto rgba = storedAs(made, texture::Gpu::kRgba8);
    QVERIFY2(rgba.has_value(), rgba ? "" : rgba.error().message.c_str());
    QCOMPARE(rgba->format(), texture::Gpu::kRgba8);
    const texture::Level& top = rgba->levels().front();
    QCOMPARE(top.bytes.size(), std::size_t{8} * 8 * 4);
    // Each 4x4 block its own color: (column * 100, row * 100, 50, 255).
    const auto at = [&top](std::size_t x, std::size_t y, std::size_t c) {
      return std::to_integer<int>(top.bytes[(y * 8 + x) * 4 + c]);
    };
    QCOMPARE(at(0, 0, 0), 0);
    QCOMPARE(at(5, 1, 0), 100);
    QCOMPARE(at(1, 6, 1), 100);
    QCOMPARE(at(7, 7, 2), 50);
    QCOMPARE(at(7, 7, 3), 255);
  }

  // On the CPU, for the button that makes every thumbnail (the user,
  // 2026-12-24): the whole pyramid, stored and read back close to the
  // picture, the same from several threads at once as from one.
  void compressedOnTheCpu_data() {
    QTest::addColumn<texture::Gpu>("blocks");
    QTest::addColumn<int>("bytes");
    QTest::newRow("4x4") << texture::Gpu::kAstc4x4 << 50 * 30 * 16;
    QTest::newRow("6x6") << texture::Gpu::kAstc6x6 << 34 * 20 * 16;
    QTest::newRow("8x8") << texture::Gpu::kAstc8x8 << 25 * 15 * 16;
  }
  void compressedOnTheCpu() {
    QFETCH(texture::Gpu, blocks);
    QFETCH(int, bytes);
    const image::Pixels source = photo({200, 120});
    const auto alone = texture::compress(source, blocks);
    QVERIFY(alone.has_value());
    QCOMPARE(alone->format(), blocks);
    QCOMPARE(alone->width(), 200U);
    QCOMPARE(alone->levels().size(),
             texture::pyramid(photo({200, 120})).size());
    QCOMPARE(alone->levels().front().bytes.size(),
             static_cast<std::size_t>(bytes));
    QCOMPARE(alone->levels().back().width, 1U);

    std::array<std::vector<std::byte>, 4> made;
    {
      std::vector<std::jthread> threads;
      for (auto& got : made) {
        threads.emplace_back([&got, &source, blocks] {
          if (const auto levels = texture::compress(source, blocks)) {
            got = levels->levels().front().bytes;
          }
        });
      }
    }
    for (const auto& got : made) {
      QVERIFY(got == alone->levels().front().bytes);
    }

    const auto file = texture::KtxImg::store(*alone);
    QVERIFY(file.has_value());
    // For the GPU, the blocks it has; for the rest, pixels.
    const auto sent = file->transcode(texture::Gpu::kAstc4x4, 100);
    QVERIFY(sent.has_value());
    QCOMPARE(sent->format(), blocks);
    QCOMPARE(sent->width(), 100U);
    const auto back = file->transcode(texture::Gpu::kRgba8, 0);
    QVERIFY(back.has_value());
    const double sharp = psnr(source, back->levels().front());
    QVERIFY2(sharp > 36, qPrintable(QString::number(sharp)));
    QVERIFY(!texture::compress(image::Pixels{}).has_value());
    QVERIFY(!texture::compress(source, texture::Gpu::kRgba8).has_value());
  }

  // The media notification asks for 256 of a 2048 page: only those levels are
  // decoded (owl-stl 0.25.0), and they are the same ones.
  void astcDecodesOnlyWhatIsAsked() {
    std::vector<texture::Level> levels;
    for (std::uint32_t side = 2048; side > 0; side /= 2) {
      levels.push_back(flatLevel(side, side));
    }
    const auto file = texture::KtxImg::store(
        texture::KtxTex(texture::Gpu::kAstc4x4, std::move(levels)));
    QVERIFY2(file.has_value(), file ? "" : file.error().message.c_str());
    QElapsedTimer clock;
    clock.start();
    const auto whole = file->transcode(texture::Gpu::kRgba8, 0);
    const qint64 whole_ns = clock.nsecsElapsed();
    clock.start();
    const auto small = file->transcode(texture::Gpu::kRgba8, 256);
    const qint64 small_ns = clock.nsecsElapsed();
    QVERIFY2(whole.has_value(), whole ? "" : whole.error().message.c_str());
    QVERIFY2(small.has_value(), small ? "" : small.error().message.c_str());
    QCOMPARE(small->format(), texture::Gpu::kRgba8);
    QCOMPARE(small->levels().size(), std::size_t{9});  // 256 down to 1.
    QCOMPARE(small->levels().front().width, 256U);
    for (std::size_t i = 0; i < small->levels().size(); ++i) {
      QVERIFY(small->levels()[i].bytes == whole->levels()[i + 3].bytes);
    }
    qInfo("whole %lld us, 256 %lld us", whole_ns / 1000, small_ns / 1000);
    QVERIFY(small_ns * 2 < whole_ns);
  }

  void storedRgbaStaysRgba() {
    const image::Pixels picture = photo({16, 8});
    std::vector<texture::Level> levels;
    for (const image::Pixels& level : texture::pyramid(photo({16, 8}))) {
      // pyramid's levels are packed: stride = width x 4
      const std::span<const std::byte> all{
          level.row(0), static_cast<std::size_t>(level.size.width) *
                            static_cast<std::size_t>(level.size.height) * 4};
      levels.push_back({.width = static_cast<std::uint32_t>(level.size.width),
                        .height = static_cast<std::uint32_t>(level.size.height),
                        .bytes = {all.begin(), all.end()}});
    }
    QCOMPARE(levels.size(), std::size_t{5});  // 16x8 down to 1x1
    const texture::KtxTex made(texture::Gpu::kRgba8, levels);
    // Asked for ASTC, an RGBA8 file still says it is RGBA8.
    const auto back = storedAs(made, texture::Gpu::kAstc4x4);
    QVERIFY2(back.has_value(), back ? "" : back.error().message.c_str());
    QCOMPARE(back->format(), texture::Gpu::kRgba8);
    QVERIFY(back->levels().front().bytes == levels.front().bytes);
    QCOMPARE(back->levels().front().width, std::uint32_t(picture.size.width));
  }

  void storeRefusesLevelsThatAreNoPyramid() {
    QCOMPARE(texture::KtxImg::store({texture::Gpu::kAstc4x4, {}}).error().kind,
             texture::ErrorKind::kEmpty);
    // A block short.
    texture::Level cut = flatLevel(8, 8);
    cut.bytes.resize(48);
    QVERIFY(
        !texture::KtxImg::store({texture::Gpu::kAstc4x4, {cut}}).has_value());
    // The second level not half the first.
    QVERIFY(!texture::KtxImg::store(
                 {texture::Gpu::kAstc4x4, {flatLevel(8, 8), flatLevel(8, 8)}})
                 .has_value());
  }
};

QTEST_GUILESS_MAIN(TestOwlTexture)
#include "tst_owltexture.moc"

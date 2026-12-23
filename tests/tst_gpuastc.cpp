// SPDX-License-Identifier: BSD-3-Clause
// The ASTC 4x4 encoder on the GPU (GpuAstc; the user, 2026-12-20: "usar as
// threads da gpu com o opengl para o transcode"): Mesa's EGL with no
// window, on owl::glesk's thread, the shader from the resources, its blocks
// decoded back by libktx's astcenc (KtxImg::transcode) and held to the source.

#include <owl/async/thread.h>
#include <owl/glesk/glesk.h>

#include <QImage>
#include <QRandomGenerator>
#include <QtTest>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <thread>
#include <utility>
#include <vector>

#include "gpuastc.h"
#include "owl/image/image.h"
#include "owl/texture/texture.h"

namespace {

using owl::media::thumbs::GpuAstc;
using owl::texture::Gpu;

/**
 * A picture with every direction a gradient can take (the blue contraction
 * swaps the endpoints of the darkening ones), its size no multiple of 4
 * (the last blocks are partial).
 */
QImage gradient(int width, int height) {
  QImage image(width, height, QImage::Format_RGBA8888_Premultiplied);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      image.setPixelColor(
          x, y,
          QColor(x * 255 / (width - 1), 255 - y * 255 / (height - 1),
                 (x + y) * 255 / (width + height - 2)));
    }
  }
  return image;
}

/** Opaque discs on a clear field, with a soft edge: alpha's own blocks. */
QImage discs(int width, int height) {
  QImage image(width, height, QImage::Format_RGBA8888_Premultiplied);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const double dx = (x % 32) - 15.5;
      const double dy = (y % 32) - 15.5;
      const double inside = std::clamp(12.0 - std::hypot(dx, dy), 0.0, 1.0);
      QColor color(200, 60, 30);
      color.setAlphaF(static_cast<float>(inside));
      image.setPixelColor(x, y, color);
    }
  }
  return image;
}

/**
 * Noise in the four channels, the same on every run: neighbours far apart
 * show any rounding of a level's averages that isn't the CPU's.
 */
QImage noise(int width, int height) {
  QImage image(width, height, QImage::Format_RGBA8888_Premultiplied);
  QRandomGenerator random(20261223);
  for (int y = 0; y < height; ++y) {
    const std::span line(image.scanLine(y),
                         static_cast<std::size_t>(width) * 4);
    for (uchar& byte : line) byte = static_cast<uchar>(random.bounded(256));
  }
  return image;
}

/** image's pixels as owl::image's: premultiplied RGBA, rows packed. */
owl::image::Pixels pixelsOf(const QImage& image) {
  const QImage rgba =
      image.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
  owl::image::Pixels pixels =
      owl::image::Pixels::make({rgba.width(), rgba.height()});
  const auto row = static_cast<std::size_t>(rgba.width()) * 4;
  for (int y = 0; y < rgba.height(); ++y) {
    std::memcpy(pixels.row(y), rgba.constScanLine(y), row);
  }
  return pixels;
}

/** The PSNR of the decoded channels (first..first+count) against source's. */
double psnr(std::span<const std::byte> decoded, const QImage& source, int first,
            int count) {
  const QImage rgba =
      source.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
  double sum = 0;
  std::size_t samples = 0;
  for (int y = 0; y < rgba.height(); ++y) {
    const uchar* line = rgba.constScanLine(y);
    for (int x = 0; x < rgba.width(); ++x) {
      for (int c = first; c < first + count; ++c) {
        const auto at =
            static_cast<std::size_t>((y * rgba.width() + x) * 4 + c);
        const double d =
            static_cast<double>(std::to_integer<int>(decoded[at])) -
            line[static_cast<std::size_t>(x * 4 + c)];
        sum += d * d;
        ++samples;
      }
    }
  }
  const double mse = sum / static_cast<double>(samples);
  return mse == 0 ? 99.0 : 10 * std::log10(255.0 * 255.0 / mse);
}

/** texture stored as a KTX2 file and decoded back to RGBA8 by astcenc. */
owl::texture::KtxTexResult decoded(const owl::texture::KtxTex& texture) {
  auto file = owl::texture::KtxImg::store(texture);
  if (!file) return std::unexpected(file.error());
  const std::span<const std::byte> bytes = file->bytes();
  auto read =
      owl::texture::KtxImg::read(std::vector(bytes.begin(), bytes.end()));
  if (!read) return std::unexpected(read.error());
  return read->transcode(Gpu::kRgba8, 0);
}

}  // namespace

class TestGpuAstc : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    if (!GpuAstc::shared().ready()) {
      QSKIP("no EGL with OpenGL ES 3.1 here (the log says why)");
    }
  }

  // One color all over: the void-extent block, its color in 16 bits.
  void aFlatBlockIsItsColor() {
    QImage flat(4, 4, QImage::Format_RGBA8888_Premultiplied);
    flat.fill(QColor(10, 128, 250, 255));
    const auto texture = GpuAstc::shared().encode(flat);
    QVERIFY2(texture.has_value(),
             qPrintable(texture ? QString() : texture.error()));
    QCOMPARE(texture->format(), Gpu::kAstc4x4);
    const std::span<const owl::texture::Level> levels = texture->levels();
    QCOMPARE(levels.size(), std::size_t{1});
    const std::vector<std::byte>& block = levels.front().bytes;
    QCOMPARE(block.size(), std::size_t{16});
    std::array<std::uint32_t, 4> words{};
    std::memcpy(words.data(), block.data(), block.size());
    QCOMPARE(words[0], 0xFFFFFDFCU);
    QCOMPARE(words[1], 0xFFFFFFFFU);
    QCOMPARE(words[2], (10U * 257) | ((128U * 257) << 16));
    QCOMPARE(words[3], (250U * 257) | ((255U * 257) << 16));
  }

  // A gradient through partial blocks, back within 40 dB of the source.
  void aGradientComesBackClose() {
    const QImage source = gradient(301, 203);
    const auto texture = GpuAstc::shared().encode(source);
    QVERIFY2(texture.has_value(),
             qPrintable(texture ? QString() : texture.error()));
    QCOMPARE(texture->levels().front().bytes.size(), std::size_t{76} * 51 * 16);
    const auto back = decoded(*texture);
    QVERIFY2(back.has_value(), back ? "" : back.error().message.c_str());
    QCOMPARE(back->format(), Gpu::kRgba8);
    const double rgb = psnr(back->levels().front().bytes, source, 0, 3);
    QVERIFY2(rgb > 40.0, qPrintable(QStringLiteral("rgb %1 dB").arg(rgb)));
  }

  // Clear, opaque and a one-pixel soft edge between: a hard case for the
  // blocks with alpha, which have 2-bit weights (four steps; 3 bits would
  // need trit-encoded endpoints). The least-squares fit of each edge block
  // ends near 37.8 dB in color and 31.4 dB in alpha on llvmpipe (2026-12-21);
  // a broken encode lands far below. Clear and opaque blocks stay exact.
  void alphaComesBackClose() {
    const QImage source = discs(128, 96);
    const auto texture = GpuAstc::shared().encode(source);
    QVERIFY2(texture.has_value(),
             qPrintable(texture ? QString() : texture.error()));
    const auto back = decoded(*texture);
    QVERIFY2(back.has_value(), back ? "" : back.error().message.c_str());
    const double rgb = psnr(back->levels().front().bytes, source, 0, 3);
    const double alpha = psnr(back->levels().front().bytes, source, 3, 1);
    QVERIFY2(rgb > 35.0, qPrintable(QStringLiteral("rgb %1 dB").arg(rgb)));
    QVERIFY2(alpha > 28.0,
             qPrintable(QStringLiteral("alpha %1 dB").arg(alpha)));
    // The middle of a disc (opaque) and a corner (clear) come back exact.
    const std::span<const owl::texture::Level> levels = back->levels();
    const std::vector<std::byte>& pixels = levels.front().bytes;
    const auto at = [&pixels](int x, int y, int c) {
      return std::to_integer<int>(
          pixels[static_cast<std::size_t>((y * 128 + x) * 4 + c)]);
    };
    QCOMPARE(at(16, 16, 3), 255);
    QCOMPARE(at(16, 16, 0), 200);
    QCOMPARE(at(0, 0, 3), 0);
    QCOMPARE(at(0, 0, 0), 0);
  }

  // A page's whole pyramid: every level its blocks, sent back as stored.
  void aPyramidKeepsEveryLevel() {
    const QImage source = gradient(64, 32);
    const auto texture = GpuAstc::shared().encodePyramid(pixelsOf(source));
    QVERIFY2(texture.has_value(),
             qPrintable(texture ? QString() : texture.error()));
    const std::span<const owl::texture::Level> levels = texture->levels();
    QCOMPARE(levels.size(), std::size_t{7});  // 64x32 down to 1x1
    for (const owl::texture::Level& level : levels) {
      QCOMPARE(level.bytes.size(), std::size_t{(level.width + 3) / 4} *
                                       ((level.height + 3) / 4) * 16);
    }
    QCOMPARE(levels.back().width, 1U);
    auto file = owl::texture::KtxImg::store(*texture);
    QVERIFY2(file.has_value(), file ? "" : file.error().message.c_str());
    const std::span<const std::byte> bytes = file->bytes();
    auto read =
        owl::texture::KtxImg::read(std::vector(bytes.begin(), bytes.end()));
    QVERIFY(read.has_value());
    const auto astc = read->transcode(Gpu::kAstc4x4, 0);
    QVERIFY(astc.has_value());
    QCOMPARE(astc->format(), Gpu::kAstc4x4);
    QCOMPARE(astc->levels().size(), levels.size());
    QVERIFY(astc->levels().front().bytes == levels.front().bytes);
  }

  void aPyramidIsItsLevelsOneByOne_data() {
    QTest::addColumn<QImage>("source");
    QTest::newRow("soft edges") << discs(150, 94);
    QTest::newRow("even sides") << noise(256, 192);
    QTest::newRow("odd sides") << noise(333, 77);
    QTest::newRow("a side above a power of two") << noise(257, 129);
    QTest::newRow("one row") << noise(301, 1);
    QTest::newRow("one column") << noise(1, 203);
    QTest::newRow("one pixel") << noise(1, 1);
  }

  // The GPU makes the smaller levels itself, from the largest: each is the
  // CPU's pyramid's to the bit, so its blocks are that level's alone.
  void aPyramidIsItsLevelsOneByOne() {
    QFETCH(const QImage, source);
    const auto pyramid = owl::texture::pyramid(pixelsOf(source));
    const auto texture = GpuAstc::shared().encodePyramid(pixelsOf(source));
    QVERIFY2(texture.has_value(),
             qPrintable(texture ? QString() : texture.error()));
    QCOMPARE(texture->levels().size(), pyramid.size());
    for (std::size_t i = 0; i < pyramid.size(); ++i) {
      const owl::image::Pixels& level = pyramid[i];
      const auto alone = GpuAstc::shared().encode(
          std::span(level.data.get(),
                    level.stride * static_cast<std::size_t>(level.size.height)),
          level.size.width, level.size.height);
      QVERIFY(alone.has_value());
      QVERIFY2(texture->levels()[i].bytes == *alone,
               qPrintable(QStringLiteral("level %1").arg(i)));
    }
  }

  // The thumbnails' threads and the strips' ask at the same time: each gets
  // its own blocks back.
  void severalThreadsAtOnce() {
    const std::array<QImage, 3> sources{gradient(150, 94), discs(128, 64),
                                        gradient(33, 21)};
    std::array<std::vector<std::byte>, 3> alone;
    for (std::size_t i = 0; i < sources.size(); ++i) {
      const auto texture = GpuAstc::shared().encode(sources[i]);
      QVERIFY(texture.has_value());
      alone[i] = texture->levels().front().bytes;
    }
    std::atomic<int> right = 0;
    {
      std::vector<owl::async::thread<std::jthread>> threads;
      for (std::size_t i = 0; i < sources.size(); ++i) {
        threads.push_back(owl::async::thread<std::jthread>::create(
            "encode", [&right, &source = sources[i], &blocks = alone[i]] {
              for (int turn = 0; turn < 10; ++turn) {
                if (!GpuAstc::shared().ready()) continue;
                const auto texture =
                    GpuAstc::shared().encodePyramid(pixelsOf(source));
                if (texture && texture->levels().front().bytes == blocks) {
                  ++right;
                }
              }
            }));
      }
    }  // joined
    QCOMPARE(right.load(), 30);
  }

  // What is current on the caller's thread (Qt's render thread) stays so.
  void theCallersContextStays() {
    auto context = owl::glesk::Context::create();
    QVERIFY(context.has_value());
    const auto current = context->make_current();
    QVERIFY(current.has_value());
    glClearColor(0.25F, 0.5F, 0.75F, 1.0F);
    QVERIFY(GpuAstc::shared().encode(gradient(16, 16)).has_value());
    std::array<GLfloat, 4> color{};
    glGetFloatv(GL_COLOR_CLEAR_VALUE, color.data());
    QCOMPARE(color[0], 0.25F);
    QCOMPARE(color[2], 0.75F);
    QCOMPARE(glGetError(), GLenum{GL_NO_ERROR});
  }

  // Bytes that are not width x height pixels are refused, not read past.
  void wrongBytesAreRefused() {
    const std::array<std::byte, 10> few{};
    QVERIFY(!GpuAstc::shared().encode(few, 4, 4).has_value());
    QVERIFY(!GpuAstc::shared().encode(few, 0, 4).has_value());
  }
};

QTEST_GUILESS_MAIN(TestGpuAstc)
#include "tst_gpuastc.moc"

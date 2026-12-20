// SPDX-License-Identifier: BSD-3-Clause

#include <owl/texture/texture.h>

#include <QSize>
#include <QTest>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "compressedtexture.h"
#include "gpuformats.h"

// The thumbnails' texture factory (the ASTC thumbnails plan, 2026-12-18): it
// hands Qt the KTX2 page's levels, sent to the GPU by the vkl's vkg. Without
// a GL context (these tests) the app asks for RGBA instead.
class TestCompressedTexture : public QObject {
  Q_OBJECT

 private slots:
  void factoryReportsSizeAndBytes() {
    using owl::texture::Gpu;
    std::vector<owl::texture::Level> levels;
    std::size_t total = 0;
    std::uint32_t width = 64;
    std::uint32_t height = 32;
    for (;;) {
      // ASTC 4x4: 16 bytes for each block of 4x4 pixels, rounded up
      const std::size_t bytes = ((width + 3) / 4) * ((height + 3) / 4) * 16;
      levels.push_back({width, height, std::vector<std::byte>(bytes)});
      total += bytes;
      if (width == 1 && height == 1) break;
      width = width > 1 ? width / 2 : 1;
      height = height > 1 ? height / 2 : 1;
    }
    QCOMPARE(levels.size(), std::size_t{7});
    const owl::media::thumbs::CompressedTextureFactory factory(
        std::make_shared<const owl::texture::KtxTex>(Gpu::kAstc4x4,
                                                     std::move(levels)));
    QCOMPARE(factory.textureSize(), QSize(64, 32));
    QCOMPARE(factory.textureByteCount(), static_cast<int>(total));
    QVERIFY(factory.image().isNull());  // no pixels on the CPU
  }

  void withoutGlTheFormatIsRgba() {
    QVERIFY(!owl::media::thumbs::gpuformats::astcOnGpu());
    QCOMPARE(owl::media::thumbs::gpuformats::gpu(), owl::texture::Gpu::kRgba8);
  }
};

QTEST_GUILESS_MAIN(TestCompressedTexture)
#include "tst_compressedtexture.moc"

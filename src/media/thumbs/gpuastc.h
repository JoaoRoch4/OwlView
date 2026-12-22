// SPDX-License-Identifier: BSD-3-Clause
#ifndef GPUASTC_H
#define GPUASTC_H

#include <owl/texture/texture.h>

#include <QImage>
#include <QString>
#include <cstddef>
#include <expected>
#include <memory>
#include <span>
#include <vector>

#include "threadsafety.h"

namespace owl::media::thumbs {

/**
 * Pictures to ASTC 4x4 on the GPU, by a compute shader (the user,
 * 2026-12-20: "usar as threads da gpu com o opengl para o transcode"):
 * a long picture's blocks and the thumbnails' pages, in place of the CPU's
 * UASTC encoder. The shader (:/shaders/astc4x4.comp.gles) runs through
 * owl::gl in an OpenGL ES context of its own, made by EGL with no window,
 * so any thread may call this; one encode at a time.
 */
class GpuAstc {
 public:
  /** The app's encoder, never destroyed. */
  static GpuAstc& shared();

  GpuAstc() = default;
  ~GpuAstc();
  GpuAstc(const GpuAstc&) = delete;
  GpuAstc& operator=(const GpuAstc&) = delete;

  /**
   * Whether it encodes here: the context, OpenGL ES 3.1's compute and the
   * shader, made on the first call (any thread); a failure is logged once
   * and stays.
   */
  bool ready() OWL_EXCLUDES(mutex_);

  /**
   * width x height pixels (premultiplied RGBA8, rows packed from the top)
   * as ASTC 4x4 blocks, rows of blocks from the top; or why not.
   */
  std::expected<std::vector<std::byte>, QString> encode(
      std::span<const std::byte> pixels, int width, int height)
      OWL_EXCLUDES(mutex_);

  /** image (any format) as one ASTC 4x4 level. */
  std::expected<owl::texture::KtxTex, QString> encode(const QImage& image)
      OWL_EXCLUDES(mutex_);

  /** pixels' whole mip pyramid (owl::texture::pyramid) as ASTC 4x4. */
  std::expected<owl::texture::KtxTex, QString> encodePyramid(
      owl::image::Pixels pixels) OWL_EXCLUDES(mutex_);

 private:
  struct Gl;

  /** Pixels to encode: premultiplied RGBA8, rows packed from the top. */
  struct Picture {
    std::span<const std::byte> pixels;
    int width = 0;
    int height = 0;
  };

  /** The context, made on the first call; null when it can't be. */
  Gl* gl() OWL_REQUIRES(mutex_);
  /**
   * The pictures' blocks, in their order, with the lock held and the context
   * made: every dispatch first, then one wait for all of them.
   */
  std::expected<std::vector<std::vector<std::byte>>, QString> run(
      Gl& gl, std::span<const Picture> pictures) OWL_REQUIRES(mutex_);

  owl::core::Mutex mutex_;
  std::unique_ptr<Gl> gl_ OWL_GUARDED_BY(mutex_);
  bool tried_ OWL_GUARDED_BY(mutex_) = false; /**< gl() tried once. */
};

}  // namespace owl::media::thumbs

#endif  // GPUASTC_H

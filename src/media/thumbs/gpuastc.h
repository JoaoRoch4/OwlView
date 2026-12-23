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
 * UASTC encoder. The shaders (:/shaders/, astc4x4.comp.gles and, for a
 * pyramid's levels, halve.comp.gles) run through owl::gl on an
 * owl::glesk::GpuThread, a thread with an OpenGL ES context of its own and no
 * window (2026-12-22), so any thread may call this, and what is current on the
 * caller's is never touched. The caller waits for its blocks, 15 s at most (a
 * GPU that hangs is an error, not a wait forever); encodes run in the order
 * they come.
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
   * Whether it encodes here: the thread, its OpenGL ES 3.2 context and the
   * shader, made on the first call (any thread); a failure is logged once
   * and stays, and so does a GPU reset. False too while the GPU hangs.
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

  /**
   * pixels' whole mip pyramid as ASTC 4x4. The GPU makes the levels too, the
   * same to the bit as owl::texture::pyramid's: only pixels go up to it.
   */
  std::expected<owl::texture::KtxTex, QString> encodePyramid(
      owl::image::Pixels pixels) OWL_EXCLUDES(mutex_);

 private:
  struct Gl;

  /** Pixels to encode: premultiplied RGBA8, rows packed from the top. */
  struct Picture {
    std::span<const std::byte> pixels;
    int width = 0;
    int height = 0;
    bool pyramid = false; /**< Its smaller levels too, down to 1x1. */
  };

  /** The encoder, made on the first call; null when it can't be. */
  Gl* gl() OWL_EXCLUDES(mutex_);
  /**
   * picture's levels in blocks, the largest first: every dispatch first, then
   * one wait for all of them. owner keeps the pixels alive for as long as the
   * job may read them, past the caller's patience too.
   */
  std::expected<std::vector<owl::texture::Level>, QString> run(
      Picture picture, std::shared_ptr<const void> owner) OWL_EXCLUDES(mutex_);

  owl::core::Mutex mutex_; /**< Only while the encoder is made. */
  std::unique_ptr<Gl> gl_ OWL_GUARDED_BY(mutex_);
  bool tried_ OWL_GUARDED_BY(mutex_) = false; /**< gl() tried once. */
};

}  // namespace owl::media::thumbs

#endif  // GPUASTC_H

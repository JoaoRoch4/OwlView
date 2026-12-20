// SPDX-License-Identifier: BSD-3-Clause

#ifndef COMPRESSEDTEXTURE_H
#define COMPRESSEDTEXTURE_H

#include <owl/texture/texture.h>

#include <QImage>
#include <QQuickTextureFactory>
#include <QSize>
#include <memory>

class QQuickWindow;
class QSGTexture;

namespace owl::media::thumbs {
/**
 * A thumbnail's page as Qt's texture (the ASTC thumbnails plan,
 * 2026-12-18): its levels, already in the GPU's format, sent by the vkl's
 * vkg (owl::gl) and handed to the scene graph as a native GL texture with
 * mipmaps. The GL texture dies with the QSGTexture: it is kept by a child
 * of it, deleted on the render thread.
 */
class CompressedTextureFactory final : public QQuickTextureFactory {
 public:
  explicit CompressedTextureFactory(
      std::shared_ptr<const owl::texture::KtxTex> texture);

  /** The render thread: the GL texture, or null when GL refuses it. */
  QSGTexture* createTexture(QQuickWindow* window) const override;
  QSize textureSize() const override;
  /** Every level's bytes: what the GPU holds. */
  int textureByteCount() const override;
  /** None: the levels are for the GPU only. */
  QImage image() const override { return {}; }

 private:
  std::shared_ptr<const owl::texture::KtxTex> texture_;
};
}  // namespace owl::media::thumbs

#endif  // COMPRESSEDTEXTURE_H

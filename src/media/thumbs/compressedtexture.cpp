// SPDX-License-Identifier: BSD-3-Clause

#include "compressedtexture.h"

#include <QtQuick/qsgtexture_platform.h>
#include <owl/gl/gl.h>

#include <QObject>
#include <QQuickWindow>
#include <QSGTexture>
#include <atomic>
#include <cstddef>
#include <utility>
#include <vector>

#include "applogcalls.h"
#include "gpuformats.h"

namespace owl::media::thumbs {

namespace {
/**
 * Owns the GL texture under its QSGTexture: Qt deletes that on the render
 * thread, with the context current, and this goes with it.
 */
class GlTextureOwner final : public QObject {
 public:
  GlTextureOwner(owl::gl::Texture texture, QObject* parent)
      : QObject(parent), texture_(std::move(texture)) {}

 private:
  owl::gl::Texture texture_;
};

/** The first upload of each format, in the log (once per run). */
std::atomic<bool> told_astc{false};
std::atomic<bool> told_rgba{false};
}  // namespace

CompressedTextureFactory::CompressedTextureFactory(
    std::shared_ptr<const owl::texture::KtxTex> texture)
    : texture_(std::move(texture)) {}

QSize CompressedTextureFactory::textureSize() const {
  return QSize(static_cast<int>(texture_->width()),
               static_cast<int>(texture_->height()));
}

int CompressedTextureFactory::textureByteCount() const {
  return static_cast<int>(texture_->byteCount());
}

QSGTexture* CompressedTextureFactory::createTexture(
    QQuickWindow* window) const {
  if (!gpuformats::gl()) return nullptr;
  const bool astc = texture_->format() == owl::texture::Gpu::kAstc4x4;
  std::vector<owl::gl::Level> levels;
  levels.reserve(texture_->levels().size());
  for (const owl::texture::Level& level : texture_->levels()) {
    levels.push_back(
        {.width = level.width, .height = level.height, .bytes = level.bytes});
  }
  auto made = owl::gl::Texture::create(
      {.width = texture_->width(),
       .height = texture_->height(),
       .format = astc ? owl::gl::Format::astc_4x4 : owl::gl::Format::rgba8,
       .levels = levels});
  if (!made) {
    owl::core::applog::warning(
        owl::core::applog::kMedia, "thumbs: upload {}x{} failed: {}",
        texture_->width(), texture_->height(), made.error().message);
    return nullptr;
  }
  if (!(astc ? told_astc : told_rgba).exchange(true)) {
    owl::core::applog::info(owl::core::applog::kMedia,
                            "thumbs: upload {} {}x{} levels {}",
                            astc ? "astc" : "rgba", texture_->width(),
                            texture_->height(), levels.size());
  }
  QQuickWindow::CreateTextureOptions options =
      QQuickWindow::TextureHasAlphaChannel;
  if (levels.size() > 1) options |= QQuickWindow::TextureHasMipmaps;
  QSGTexture* texture = QNativeInterface::QSGOpenGLTexture::fromNative(
      made->id(), window, textureSize(), options);
  if (texture != nullptr) new GlTextureOwner(std::move(*made), texture);
  return texture;
}

}  // namespace owl::media::thumbs

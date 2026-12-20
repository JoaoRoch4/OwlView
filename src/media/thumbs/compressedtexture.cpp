// SPDX-License-Identifier: BSD-3-Clause

#include "compressedtexture.h"

#include <QtQuick/qsgtexture_platform.h>
#include <owl/gl/gl.h>

#include <QObject>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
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
/** The first GL error someone else left, in the log (once per run). */
std::atomic<bool> told_stale{false};

/**
 * Clears the GL errors left pending before an upload. The vkg reads
 * glGetError once, after its own calls, and would blame them on the page:
 * Qt runs glGenerateMipmap on each new texture handed over with mipmaps (the
 * thumbnails' Image has mipmap: true), and GLES refuses it on ASTC with
 * GL_INVALID_OPERATION (0x0502), leaving the levels as they were. At most 8
 * reads: a lost context answers forever.
 */
void clearStaleErrors() {
  QOpenGLContext* context = QOpenGLContext::currentContext();
  if (context == nullptr) return;
  QOpenGLFunctions* functions = context->functions();
  for (int read = 0; read < 8; ++read) {
    const GLenum error = functions->glGetError();
    if (error == GL_NO_ERROR) return;
    if (!told_stale.exchange(true)) {
      owl::core::applog::info(owl::core::applog::kMedia,
                              "thumbs: GL error 0x{:04x} was pending before an "
                              "upload, cleared",
                              error);
    }
  }
}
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
  clearStaleErrors();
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

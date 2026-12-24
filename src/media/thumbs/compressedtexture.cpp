// SPDX-License-Identifier: BSD-3-Clause

#include "compressedtexture.h"

#include <GLES3/gl32.h>
#include <QtQuick/qsgtexture_platform.h>
#include <owl/gl/gl.h>

#include <QObject>
#include <QQuickWindow>
#include <QSGTexture>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "applogcalls.h"
#include "gpuformats.h"

namespace owl::media::thumbs {

namespace {
/**
 * A texture of ASTC 6x6 or 8x8 levels, made here with GLES's own calls: the
 * vkg's formats are 4x4 and pixels. The same GPUs sample it (one extension
 * brings every block size). Made and destroyed on the render thread, with Qt's
 * context current.
 */
class SmallTexture {
 public:
  explicit SmallTexture(const owl::texture::KtxTex& texture) {
    GLint before = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &before);
    glGenTextures(1, &id_);
    glBindTexture(GL_TEXTURE_2D, id_);
    const auto levels = texture.levels();
    const auto side = [](std::uint32_t length) {
      return static_cast<GLsizei>(length);
    };
    const GLenum format = texture.format() == owl::texture::Gpu::kAstc8x8
                              ? GL_COMPRESSED_RGBA_ASTC_8x8
                              : GL_COMPRESSED_RGBA_ASTC_6x6;
    glTexStorage2D(GL_TEXTURE_2D, static_cast<GLsizei>(levels.size()), format,
                   side(texture.width()), side(texture.height()));
    for (std::size_t i = 0; i < levels.size(); ++i) {
      const owl::texture::Level& level = levels[i];
      glCompressedTexSubImage2D(GL_TEXTURE_2D, static_cast<GLint>(i), 0, 0,
                                side(level.width), side(level.height), format,
                                static_cast<GLsizei>(level.bytes.size()),
                                level.bytes.data());
    }
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(before));
    error_ = glGetError();
  }
  ~SmallTexture() {
    if (id_ != 0) glDeleteTextures(1, &id_);
  }
  SmallTexture(SmallTexture&& other) noexcept
      : id_(std::exchange(other.id_, 0)), error_(other.error_) {}
  SmallTexture(const SmallTexture&) = delete;
  SmallTexture& operator=(const SmallTexture&) = delete;
  SmallTexture& operator=(SmallTexture&&) = delete;

  GLuint id() const { return id_; }
  /** GL_NO_ERROR when every level went. */
  GLenum error() const { return error_; }

 private:
  GLuint id_ = 0;
  GLenum error_ = GL_NO_ERROR;
};

/** The first upload of each format, in the log (once per run). */
std::array<std::atomic<bool>, 4> told{};

const char* nameOf(owl::texture::Gpu format) {
  switch (format) {
    case owl::texture::Gpu::kAstc4x4:
      return "astc";
    case owl::texture::Gpu::kAstc6x6:
      return "astc 6x6";
    case owl::texture::Gpu::kAstc8x8:
      return "astc 8x8";
    case owl::texture::Gpu::kRgba8:
      break;
  }
  return "rgba";
}
/**
 * Owns the GL texture under its QSGTexture: Qt deletes that on the render
 * thread, with the context current, and this goes with it.
 */
class GlTextureOwner final : public QObject {
 public:
  using Texture = std::variant<owl::gl::Texture, SmallTexture>;
  GlTextureOwner(Texture texture, QObject* parent)
      : QObject(parent), texture_(std::move(texture)) {}

 private:
  Texture texture_;
};

/** The first GL error someone else left, in the log (once per run). */
std::atomic<bool> told_stale{false};

/**
 * Clears the GL errors left pending before an upload. The vkg reads
 * glGetError once, after its own calls, and would blame them on the page:
 * Qt runs glGenerateMipmap on each new texture handed over with mipmaps (the
 * thumbnails' Image has mipmap: true), and GLES refuses it on ASTC with
 * GL_INVALID_OPERATION (0x0502), leaving the levels as they were. At most 8
 * reads: a lost context answers forever. GLES's own glGetError answers for
 * the context current on this thread, Qt's here.
 */
void clearStaleErrors() {
  for (int read = 0; read < 8; ++read) {
    const GLenum error = glGetError();
    if (error == GL_NO_ERROR) return;
    if (!told_stale.exchange(true)) {
      owl::core::applog::info(owl::core::applog::kMedia,
                              "thumbs: GL error 0x{:04x} was pending before an "
                              "upload, cleared",
                              error);
    }
  }
}
/** page's levels on the GPU, or why not. */
std::expected<GlTextureOwner::Texture, std::string> upload(
    const owl::texture::KtxTex& page) {
  if (page.format() == owl::texture::Gpu::kAstc6x6 ||
      page.format() == owl::texture::Gpu::kAstc8x8) {
    SmallTexture made(page);
    if (made.error() != GL_NO_ERROR) {
      return std::unexpected(std::format("GL error 0x{:04x}", made.error()));
    }
    return GlTextureOwner::Texture(std::move(made));
  }
  std::vector<owl::gl::Level> levels;
  levels.reserve(page.levels().size());
  for (const owl::texture::Level& level : page.levels()) {
    levels.push_back(
        {.width = level.width, .height = level.height, .bytes = level.bytes});
  }
  auto made = owl::gl::Texture::create(
      {.width = page.width(),
       .height = page.height(),
       .format = page.format() == owl::texture::Gpu::kAstc4x4
                     ? owl::gl::Format::astc_4x4
                     : owl::gl::Format::rgba8,
       .levels = levels});
  if (!made) return std::unexpected(made.error().message);
  return GlTextureOwner::Texture(std::move(*made));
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
  clearStaleErrors();
  auto made = upload(*texture_);
  if (!made) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "thumbs: upload {} {}x{} failed: {}",
                               nameOf(texture_->format()), texture_->width(),
                               texture_->height(), made.error());
    return nullptr;
  }
  const auto levels = texture_->levels().size();
  if (!told.at(static_cast<std::size_t>(texture_->format())).exchange(true)) {
    owl::core::applog::info(owl::core::applog::kMedia,
                            "thumbs: upload {} {}x{} levels {}",
                            nameOf(texture_->format()), texture_->width(),
                            texture_->height(), levels);
  }
  QQuickWindow::CreateTextureOptions options =
      QQuickWindow::TextureHasAlphaChannel;
  if (levels > 1) options |= QQuickWindow::TextureHasMipmaps;
  const GLuint id =
      std::visit([](const auto& texture) { return texture.id(); }, *made);
  QSGTexture* texture = QNativeInterface::QSGOpenGLTexture::fromNative(
      id, window, textureSize(), options);
  if (texture != nullptr) new GlTextureOwner(std::move(*made), texture);
  return texture;
}

}  // namespace owl::media::thumbs

// SPDX-License-Identifier: BSD-3-Clause
#include "gpuastc.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <dlfcn.h>
#include <owl/gl/gl.h>

#include <QFile>
#include <QImage>
#include <QString>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <utility>

#include "applogcalls.h"
#include "gpuformats.h"

namespace owl::media::thumbs {

namespace {

/** The shader, from the resources (CMakeLists.txt, "shaders"). */
constexpr auto kShader = ":/shaders/astc4x4.comp.gles";
/** Its workgroup: 8 x 8 blocks (the shader's local_size). */
constexpr std::uint32_t kGroup = 8;

/** The shader's push constants: the picture and its blocks. */
struct Push {
  std::uint32_t width;
  std::uint32_t height;
  std::uint32_t columns;
  std::uint32_t rows;
};
static_assert(sizeof(Push) == 16);

/**
 * GL functions for owl::gl through EGL, as Qt's EGL contexts load them:
 * eglGetProcAddress, else the libraries' own symbols (an EGL that names
 * only extensions).
 */
owl::gl::Proc eglProc(const char* name) {
  if (const auto found = eglGetProcAddress(name)) return found;
  return std::bit_cast<owl::gl::Proc>(dlsym(RTLD_DEFAULT, name));
}

/** The context that was current on this thread, put back when done. */
struct Current {
  EGLDisplay display = eglGetCurrentDisplay();
  EGLSurface draw = eglGetCurrentSurface(EGL_DRAW);
  EGLSurface read = eglGetCurrentSurface(EGL_READ);
  EGLContext context = eglGetCurrentContext();

  void restore() const {
    if (context != EGL_NO_CONTEXT) eglMakeCurrent(display, draw, read, context);
  }
};

}  // namespace

/**
 * The encoder's own EGL display, context and 1x1 pbuffer, and the shader
 * linked in that context. Off Android, Mesa's surfaceless display, apart
 * from Qt's (the tests, the X11 build); on Android the default one, which
 * Qt shares, so it is never terminated.
 */
struct GpuAstc::Gl {
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLContext context = EGL_NO_CONTEXT;
  EGLSurface surface = EGL_NO_SURFACE;
  bool own_display = false; /**< Ours to terminate. */
  std::optional<owl::gl::pipeline<owl::gl::kind::compute>> pipeline;
  GLint largest = 0; /**< GL_MAX_SHADER_STORAGE_BLOCK_SIZE. */

  Gl() = default;
  Gl(const Gl&) = delete;
  Gl& operator=(const Gl&) = delete;

  /** Makes it current on this thread; whether it could. */
  bool use() const {
    return eglMakeCurrent(display, surface, surface, context) == EGL_TRUE;
  }

  ~Gl() {
    if (display == EGL_NO_DISPLAY) return;
    if (context != EGL_NO_CONTEXT) {
      // The program goes with the context current.
      const Current before;
      if (use()) pipeline.reset();
      eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
      before.restore();
      eglDestroyContext(display, context);
    }
    if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
    if (own_display) eglTerminate(display);
  }
};

/**
 * Never destroyed, on purpose: at exit EGL may already be torn down (Mesa
 * finishes its displays in an atexit handler registered after this one),
 * and the process takes the context with it anyway.
 */
GpuAstc& GpuAstc::shared() {
  static GpuAstc* const encoder = std::make_unique<GpuAstc>().release();
  return *encoder;
}

GpuAstc::~GpuAstc() = default;

bool GpuAstc::ready() {
  const owl::core::MutexLocker lock(&mutex_);
  return gl() != nullptr;
}

/**
 * The context on the first call: EGL's display, a GLES 3.1 context with a
 * 1x1 pbuffer (no window, and no surfaceless extension needed), owl::gl's
 * functions, the shader. Every step that fails says why, once.
 */
GpuAstc::Gl* GpuAstc::gl() {
  if (tried_) return gl_.get();
  tried_ = true;
  auto made = std::make_unique<Gl>();
  const auto fail = [](const char* why) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "gpu astc: no encoder: {} (EGL error 0x{:04x})",
                               why, eglGetError());
    return nullptr;
  };
#ifndef Q_OS_ANDROID
  if (const auto platform = std::bit_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(
          eglGetProcAddress("eglGetPlatformDisplayEXT"))) {
    made->display =
        platform(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
    made->own_display = made->display != EGL_NO_DISPLAY;
  }
#endif
  if (made->display == EGL_NO_DISPLAY) {
    made->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  }
  if (made->display == EGL_NO_DISPLAY ||
      eglInitialize(made->display, nullptr, nullptr) == EGL_FALSE) {
    made->own_display = false;
    return fail("no EGL display");
  }
  if (eglBindAPI(EGL_OPENGL_ES_API) == EGL_FALSE) return fail("no OpenGL ES");
  constexpr std::array<EGLint, 5> kConfig{EGL_RENDERABLE_TYPE,
                                          EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE,
                                          EGL_PBUFFER_BIT, EGL_NONE};
  EGLConfig config = nullptr;
  EGLint configs = 0;
  if (eglChooseConfig(made->display, kConfig.data(), &config, 1, &configs) ==
          EGL_FALSE ||
      configs < 1) {
    return fail("no GLES 3 pbuffer config");
  }
  constexpr std::array<EGLint, 5> kSurface{EGL_WIDTH, 1, EGL_HEIGHT, 1,
                                           EGL_NONE};
  made->surface =
      eglCreatePbufferSurface(made->display, config, kSurface.data());
  if (made->surface == EGL_NO_SURFACE) return fail("no pbuffer");
  constexpr std::array<EGLint, 5> kContext{
      EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE};
  made->context =
      eglCreateContext(made->display, config, EGL_NO_CONTEXT, kContext.data());
  if (made->context == EGL_NO_CONTEXT) return fail("no GLES 3.1 context");

  const Current before;
  if (!made->use()) return fail("context not made current");
  const auto release = [&made, &before] {
    eglMakeCurrent(made->display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                   EGL_NO_CONTEXT);
    before.restore();
  };
  if (!gpuformats::loadGl(&eglProc)) {
    release();
    return fail("owl::gl not loaded");
  }
  QFile file(QString::fromLatin1(kShader));
  if (!file.open(QIODevice::ReadOnly)) {
    release();
    return fail("no shader in the resources");
  }
  auto shader = owl::gl::shader<owl::gl::Stage::compute>::from_text(
      file.readAll().toStdString(), "astc4x4.comp.gles");
  auto pipeline = shader ? owl::gl::pipeline<owl::gl::kind::compute>::create(
                               {.shader = *shader, .name = "astc4x4"})
                         : std::unexpected{shader.error()};
  if (!pipeline) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "gpu astc: no encoder: {}",
                               pipeline.error().report());
    release();
    return nullptr;
  }
  made->pipeline.emplace(std::move(*pipeline));
  const auto integers =
      std::bit_cast<PFNGLGETINTEGERVPROC>(eglProc("glGetIntegerv"));
  const auto strings =
      std::bit_cast<PFNGLGETSTRINGPROC>(eglProc("glGetString"));
  if (integers != nullptr) {
    integers(GL_MAX_SHADER_STORAGE_BLOCK_SIZE, &made->largest);
  }
  const auto text = [strings](GLenum name) {
    const GLubyte* value = strings != nullptr ? strings(name) : nullptr;
    return value != nullptr ? std::string(std::bit_cast<const char*>(value))
                            : std::string("?");
  };
  owl::core::applog::info(owl::core::applog::kMedia,
                          "gpu astc: encoder on {} ({}), buffers up to {} MB",
                          text(GL_RENDERER), text(GL_VERSION),
                          made->largest >> 20);
  release();
  gl_ = std::move(made);
  return gl_.get();
}

std::expected<std::vector<std::byte>, QString> GpuAstc::encode(
    std::span<const std::byte> pixels, int width, int height) {
  const owl::core::MutexLocker lock(&mutex_);
  Gl* context = gl();
  if (context == nullptr) return std::unexpected(QStringLiteral("no encoder"));
  const Picture one{.pixels = pixels, .width = width, .height = height};
  auto blocks = run(*context, std::span(&one, 1));
  if (!blocks) return std::unexpected(blocks.error());
  return std::move(blocks->front());
}

/**
 * One dispatch per picture: its pixels in a storage buffer, a block per
 * invocation into another. The blocks are read back only after the last
 * dispatch, so this thread waits for the GPU once and not for every level of
 * a pyramid (nine at 256x192), with the context made current once too.
 */
std::expected<std::vector<std::vector<std::byte>>, QString> GpuAstc::run(
    Gl& context, std::span<const Picture> pictures) {
  for (const Picture& picture : pictures) {
    if (picture.width <= 0 || picture.height <= 0) {
      return std::unexpected(QStringLiteral("no pixels"));
    }
    if (picture.pixels.size() != static_cast<std::size_t>(picture.width) *
                                     static_cast<std::size_t>(picture.height) *
                                     4) {
      return std::unexpected(QStringLiteral("%1 bytes for %2x%3 pixels")
                                 .arg(picture.pixels.size())
                                 .arg(picture.width)
                                 .arg(picture.height));
    }
    if (context.largest > 0 &&
        picture.pixels.size() > static_cast<std::size_t>(context.largest)) {
      return std::unexpected(QStringLiteral("%1x%2 is past the GPU's buffers")
                                 .arg(picture.width)
                                 .arg(picture.height));
    }
  }
  const Current before;
  if (!context.use()) {
    return std::unexpected(
        QStringLiteral("context not made current (EGL error 0x%1)")
            .arg(eglGetError(), 4, 16, QLatin1Char('0')));
  }
  std::vector<std::vector<std::byte>> out;
  out.reserve(pictures.size());
  QString failed;
  {
    std::vector<owl::gl::Buffer> made;
    made.reserve(pictures.size());
    for (const Picture& picture : pictures) {
      const auto w = static_cast<std::uint32_t>(picture.width);
      const auto h = static_cast<std::uint32_t>(picture.height);
      const Push push{
          .width = w, .height = h, .columns = (w + 3) / 4, .rows = (h + 3) / 4};
      // Deleted at the end of the turn: GL keeps it until its dispatch ran.
      auto input = owl::gl::Buffer::create({.size = picture.pixels.size(),
                                            .usage = owl::gl::Usage::storage,
                                            .data = picture.pixels});
      auto blocks =
          input ? owl::gl::Buffer::create(
                      {.size = std::size_t{push.columns} * push.rows * 16,
                       .usage = owl::gl::Usage::readback})
                : std::unexpected{input.error()};
      auto ran = blocks ? owl::gl::use(*context.pipeline)
                              .bind("pixels", *input)
                              .bind("blocks", *blocks)
                              .push(push)
                              .dispatch((push.columns + kGroup - 1) / kGroup,
                                        (push.rows + kGroup - 1) / kGroup)
                        : std::unexpected{blocks.error()};
      if (!ran) {
        failed = QString::fromStdString(ran.error().report());
        break;
      }
      made.push_back(std::move(*blocks));
    }
    if (failed.isEmpty()) {
      for (const owl::gl::Buffer& blocks : made) out.push_back(blocks.read());
    }
  }  // The buffers go while the context is current.
  eglMakeCurrent(context.display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                 EGL_NO_CONTEXT);
  before.restore();
  if (!failed.isEmpty()) return std::unexpected(failed);
  return out;
}

std::expected<owl::texture::KtxTex, QString> GpuAstc::encode(
    const QImage& image) {
  if (image.isNull()) return std::unexpected(QStringLiteral("no picture"));
  const QImage rgba =
      image.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
  const auto row = static_cast<std::size_t>(rgba.width()) * 4;
  std::vector<std::byte> packed;
  std::span<const std::byte> bytes = std::as_bytes(std::span{
      rgba.constBits(), static_cast<std::size_t>(rgba.sizeInBytes())});
  // An image over someone's buffer may have padded lines: packed here.
  if (static_cast<std::size_t>(rgba.bytesPerLine()) != row) {
    packed.resize(row * static_cast<std::size_t>(rgba.height()));
    for (int y = 0; y < rgba.height(); ++y) {
      std::memcpy(std::span(packed)
                      .subspan(static_cast<std::size_t>(y) * row, row)
                      .data(),
                  rgba.constScanLine(y), row);
    }
    bytes = packed;
  }
  auto blocks = encode(bytes, rgba.width(), rgba.height());
  if (!blocks) return std::unexpected(blocks.error());
  std::vector<owl::texture::Level> levels;
  levels.push_back({.width = static_cast<std::uint32_t>(rgba.width()),
                    .height = static_cast<std::uint32_t>(rgba.height()),
                    .bytes = std::move(*blocks)});
  return owl::texture::KtxTex{owl::texture::Gpu::kAstc4x4, std::move(levels)};
}

std::expected<owl::texture::KtxTex, QString> GpuAstc::encodePyramid(
    owl::image::Pixels pixels) {
  if (pixels.empty()) return std::unexpected(QStringLiteral("no pixels"));
  const auto pyramid = owl::texture::pyramid(std::move(pixels));
  std::vector<Picture> pictures;
  pictures.reserve(pyramid.size());
  for (const owl::image::Pixels& level : pyramid) {
    // Rows packed: every level comes from Pixels::make().
    const auto bytes =
        level.stride * static_cast<std::size_t>(level.size.height);
    pictures.push_back({.pixels = std::span(level.data.get(), bytes),
                        .width = level.size.width,
                        .height = level.size.height});
  }
  const owl::core::MutexLocker lock(&mutex_);
  Gl* context = gl();
  if (context == nullptr) return std::unexpected(QStringLiteral("no encoder"));
  auto blocks = run(*context, pictures);
  if (!blocks) return std::unexpected(blocks.error());
  std::vector<owl::texture::Level> levels;
  levels.reserve(pictures.size());
  for (std::size_t i = 0; i < pictures.size(); ++i) {
    levels.push_back({.width = static_cast<std::uint32_t>(pictures[i].width),
                      .height = static_cast<std::uint32_t>(pictures[i].height),
                      .bytes = std::move((*blocks)[i])});
  }
  return owl::texture::KtxTex{owl::texture::Gpu::kAstc4x4, std::move(levels)};
}

}  // namespace owl::media::thumbs

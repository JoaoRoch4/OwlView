// SPDX-License-Identifier: BSD-3-Clause

#include "gpuformats.h"

#include <GLES3/gl32.h>
#include <owl/gl/gl.h>

#include <QOpenGLContext>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QStringList>
#include <atomic>
#include <bit>

#include "applog.h"
#include "applogcalls.h"
#include "deviceinfo.h"

namespace owl::media::thumbs::gpuformats {

namespace {
std::atomic<bool> astc{false};

/** The driver's words are in the log: once a run, however often Qt draws anew.
 */
std::atomic<bool> told{false};

/** Whether gl() loaded the vkg's functions; two at once would do no harm. */
std::atomic<bool> loaded{false};

/**
 * The vkg's loader. The context is Qt's, so Qt names its functions: GLES's
 * on Android (eglGetProcAddress), GLX's on a desktop's X server.
 */
owl::gl::Proc proc(const char* name) {
  QOpenGLContext* context = QOpenGLContext::currentContext();
  return context != nullptr ? context->getProcAddress(name) : nullptr;
}

/** glGetString's and glGetStringi's bytes, which are chars. */
QString words(const GLubyte* value) {
  return value != nullptr
             ? QString::fromLatin1(std::bit_cast<const char*>(value))
             : QStringLiteral("?");
}

/** What the driver says of itself. In its context, its functions loaded. */
QStringList driver() {
  GLint largest = 0;
  glGetIntegerv(GL_MAX_TEXTURE_SIZE, &largest);
  GLint count = 0;
  glGetIntegerv(GL_NUM_EXTENSIONS, &count);
  QStringList extensions;
  for (GLint at = 0; at < count; ++at) {
    extensions.append(
        words(glGetStringi(GL_EXTENSIONS, static_cast<GLuint>(at))));
  }
  return {
      QStringLiteral("gpu: %1 %2, %3, GLSL %4, textures up to %5 px")
          .arg(words(glGetString(GL_VENDOR)), words(glGetString(GL_RENDERER)),
               words(glGetString(GL_VERSION)),
               words(glGetString(GL_SHADING_LANGUAGE_VERSION)))
          .arg(largest),
      QStringLiteral("gpu extensions: ") + extensions.join(u' ')};
}
}  // namespace

bool astcOnGpu() { return astc.load(std::memory_order_relaxed); }

owl::texture::Gpu gpu() {
  return astcOnGpu() ? owl::texture::Gpu::kAstc4x4 : owl::texture::Gpu::kRgba8;
}

bool gl() {
  if (loaded.load(std::memory_order_acquire)) return true;
  if (QOpenGLContext::currentContext() == nullptr) return false;
  const auto done = owl::gl::init(&proc);
  if (!done) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "thumbs: no GL for the pages' textures: {}",
                               done.error().message);
    return false;
  }
  loaded.store(true, std::memory_order_release);
  return true;
}

void watch(QQuickWindow* window) {
  QObject::connect(
      window, &QQuickWindow::sceneGraphInitialized, window,
      [window] {
        const QSGRendererInterface* renderer = window->rendererInterface();
        if (renderer == nullptr ||
            renderer->graphicsApi() != QSGRendererInterface::OpenGL || !gl()) {
          return;
        }
        if (!told.exchange(true)) {
          const QStringList said = driver();
          owl::core::deviceinfo::setGpu(said);
          for (const QString& line : said) {
            owl::core::applog::AppLog::instance().addToHeader(line);
          }
        }
        astc = owl::gl::supports(owl::gl::Format::astc_4x4);
        owl::core::applog::info(owl::core::applog::kMedia,
                                "thumbs: the GPU samples {}",
                                astc ? "ASTC 4x4" : "RGBA only");
      },
      Qt::DirectConnection);  // the render thread, its context current
}

}  // namespace owl::media::thumbs::gpuformats

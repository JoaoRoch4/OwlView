// SPDX-License-Identifier: BSD-3-Clause

#include "gpuformats.h"

#include <owl/gl/gl.h>

#include <QOpenGLContext>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <atomic>

#include "applogcalls.h"
#include "threadsafety.h"

namespace owl::media::thumbs::gpuformats {

namespace {
std::atomic<bool> astc{false};

/** Guards the vkg's loading: its functions are plain globals. */
owl::core::Mutex loading;
/** Set once they are loaded; read without the lock after that. */
std::atomic<bool> loaded{false};

/** The vkg's loader: the current context's own (vkg links no libGLES). */
owl::gl::Proc proc(const char* name) {
  QOpenGLContext* context = QOpenGLContext::currentContext();
  return context != nullptr ? context->getProcAddress(name) : nullptr;
}
}  // namespace

bool astcOnGpu() { return astc.load(std::memory_order_relaxed); }

owl::texture::Gpu gpu() {
  return astcOnGpu() ? owl::texture::Gpu::kAstc4x4 : owl::texture::Gpu::kRgba8;
}

bool loadGl(owl::gl::GetProc get) {
  if (loaded.load(std::memory_order_acquire)) return true;
  const owl::core::MutexLocker lock(&loading);
  if (loaded.load(std::memory_order_relaxed)) return true;
  const auto done = owl::gl::init(get);
  if (!done) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "thumbs: no GL for the pages' textures: {}",
                               done.error().message);
    return false;
  }
  loaded.store(true, std::memory_order_release);
  return true;
}

bool gl() {
  if (loaded.load(std::memory_order_acquire)) return true;
  if (QOpenGLContext::currentContext() == nullptr) return false;
  return loadGl(&proc);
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
        astc = owl::gl::supports(owl::gl::Format::astc_4x4);
        owl::core::applog::info(owl::core::applog::kMedia,
                                "thumbs: the GPU samples {}",
                                astc ? "ASTC 4x4" : "RGBA only");
      },
      Qt::DirectConnection);  // the render thread, its context current
}

}  // namespace owl::media::thumbs::gpuformats

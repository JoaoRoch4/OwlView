// SPDX-License-Identifier: BSD-3-Clause

#include "gpuformats.h"

#include <owl/gl/gl.h>

#include <QOpenGLContext>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <atomic>

#include "applogcalls.h"

namespace owl::media::thumbs::gpuformats {

namespace {
std::atomic<bool> astc{false};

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

bool gl() {
  if (owl::gl::ready()) return true;
  if (QOpenGLContext::currentContext() == nullptr) return false;
  const auto loaded = owl::gl::init(&proc);
  if (!loaded) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "thumbs: no GL for the pages' textures: {}",
                               loaded.error().message);
  }
  return loaded.has_value();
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

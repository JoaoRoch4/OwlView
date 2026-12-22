// SPDX-License-Identifier: BSD-3-Clause

#ifndef GPUFORMATS_H
#define GPUFORMATS_H

#include <owl/gl/gl.h>
#include <owl/texture/texture.h>

class QQuickWindow;

/**
 * @file
 * What the window's GPU samples, for the thumbnails' pages (the ASTC
 * thumbnails plan, 2026-12-18): ASTC 4x4 where the OpenGL ES context has
 * it, else plain RGBA. Asked once the scene graph is up, on its render
 * thread; anywhere else (no GL, the tests' offscreen) the answer is RGBA.
 */
namespace owl::media::thumbs::gpuformats {
/** Whether the window's GPU samples ASTC 4x4. Any thread. */
bool astcOnGpu();
/** The format the pages are transcoded to: ASTC when astcOnGpu(). */
owl::texture::Gpu gpu();
/**
 * Asks window's GPU once its scene graph starts (sceneGraphInitialized, on
 * the render thread), with OpenGL only. Call once, on the GUI thread.
 */
void watch(QQuickWindow* window);
/**
 * Loads the GL functions the vkl's vkg calls, through the current context
 * (once); whether they are there. The render thread, a context current. The
 * ASTC encoder's thread loads its own (owl::glesk): owl::gl::init takes
 * both.
 */
bool gl();
}  // namespace owl::media::thumbs::gpuformats

#endif  // GPUFORMATS_H

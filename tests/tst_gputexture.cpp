// SPDX-License-Identifier: BSD-3-Clause

#include <GLES3/gl32.h>
#include <owl/texture/texture.h>

#include <QByteArray>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSGTexture>
#include <QTest>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "compressedtexture.h"

// The app calls OpenGL ES's own functions (the user, 2026-12-23: "Passa as
// funções gl do app pra gles") inside the context Qt Quick made: here they
// must answer for that context, and an upload must go through whatever error
// Qt left behind. It needs a window drawn with OpenGL (the ci preset's xcb).
class TestGpuTexture : public QObject {
  Q_OBJECT

 private slots:
  void glesAnswersForQtsContext() {
    QByteArray gles;
    QByteArray qt;
    if (!onRenderThread([&](QQuickWindow*) {
          gles = text(glGetString(GL_RENDERER));
          qt = text(QOpenGLContext::currentContext()->functions()->glGetString(
              GL_RENDERER));
        })) {
      QSKIP("no OpenGL here (offscreen draws in software)");
    }
    QVERIFY(!gles.isEmpty());
    QCOMPARE(gles, qt);
  }

  void anUploadSurvivesAnErrorLeftBefore() {
    GLenum pending = GL_NO_ERROR;
    GLenum after = GL_INVALID_ENUM;
    bool uploaded = false;
    if (!onRenderThread([&](QQuickWindow* window) {
          QOpenGLFunctions* qt = QOpenGLContext::currentContext()->functions();
          // Twice: reading one shows it was there, the other stays pending.
          qt->glEnable(kNoSuchState);
          pending = glGetError();
          qt->glEnable(kNoSuchState);
          const owl::media::thumbs::CompressedTextureFactory factory(page());
          const std::unique_ptr<QSGTexture> texture(
              factory.createTexture(window));
          uploaded = texture != nullptr;
          after = glGetError();
        })) {
      QSKIP("no OpenGL here (offscreen draws in software)");
    }
    QCOMPARE(pending, GLenum{GL_INVALID_ENUM});
    QVERIFY(uploaded);
    QCOMPARE(after, GLenum{GL_NO_ERROR});
  }

 private:
  static constexpr GLenum kNoSuchState = 0xFFFF;

  /** glGetString's bytes, which are chars. */
  static QByteArray text(const GLubyte* value) {
    return value != nullptr ? QByteArray(std::bit_cast<const char*>(value))
                            : QByteArray();
  }

  /** A 4x4 page in RGBA with its two smaller levels. */
  static std::shared_ptr<const owl::texture::KtxTex> page() {
    std::vector<owl::texture::Level> levels;
    for (const std::uint32_t side : {4U, 2U, 1U}) {
      levels.push_back({side, side,
                        std::vector<std::byte>(std::size_t{side} * side * 4,
                                               std::byte{0x80})});
    }
    return std::make_shared<const owl::texture::KtxTex>(
        owl::texture::Gpu::kRgba8, std::move(levels));
  }

  /**
   * Runs work once on the render thread, Qt's context current; false where
   * Qt Quick draws without OpenGL.
   */
  static bool onRenderThread(const std::function<void(QQuickWindow*)>& work) {
    std::atomic<bool> done{false};
    std::atomic<bool> gl{false};
    QQuickWindow window;
    window.resize(64, 64);
    connect(
        &window, &QQuickWindow::beforeRendering, &window,
        [&] {
          if (done.load()) return;
          gl = window.rendererInterface()->graphicsApi() ==
               QSGRendererInterface::OpenGL;
          if (gl) work(&window);
          done = true;
        },
        Qt::DirectConnection);  // the render thread, its context current
    window.show();
    return QTest::qWaitFor([&] { return done.load(); }) && gl;
  }
};

QTEST_MAIN(TestGpuTexture)
#include "tst_gputexture.moc"

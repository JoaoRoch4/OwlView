// SPDX-License-Identifier: BSD-3-Clause

#include "cubeview.h"

#include <GLES3/gl3.h>

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QMatrix4x4>
#include <QMetaObject>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QOpenGLShader>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QQuickWindow>
#include <QRandomGenerator>
#include <QSGRendererInterface>
#include <QSize>
#include <QString>
#include <algorithm>
#include <array>
#include <memory>

#include "applogcalls.h"

namespace owl::presentation::demo {

namespace {

using Vec4 = std::array<float, 4>;
using Mat4 = std::array<float, 16>;

/** cube_world.glsl's World, by std140. */
struct Block {
  struct Piece {
    Vec4 at;
    Vec4 turn;
    Vec4 color;
  };
  Mat4 clip_from_world;
  Mat4 world_from_cube;
  Vec4 eye;
  Vec4 lamp;
  std::array<Piece, CubeWorld::kPieces> pieces;
};
static_assert(sizeof(Block) == 160 + 48 * CubeWorld::kPieces);
/** The least an OpenGL ES 3.0 driver holds in a block. */
static_assert(sizeof(Block) <= 16384);

/** cube_cube.vert.glsl's six faces of 11 by 11 quads. */
constexpr GLsizei kCubeVertices = 6 * 11 * 11 * 6;
constexpr GLsizei kPieceVertices = 6;
constexpr int kSamples = 4;

Vec4 vec4(QVector3D xyz, float w) { return {xyz.x(), xyz.y(), xyz.z(), w}; }

Mat4 mat4(const QMatrix4x4& from) {
  Mat4 to{};
  std::ranges::copy_n(from.constData(), 16, to.begin());
  return to;
}

Block blockOf(const CubeWorld& world, QSize pixels) {
  QMatrix4x4 world_from_cube;
  world_from_cube.rotate(world.turned());
  Block block{.clip_from_world = mat4(world.clipFromWorld()),
              .world_from_cube = mat4(world_from_cube),
              .eye = vec4(world.eye(),
                          static_cast<float>(pixels.width()) /
                              static_cast<float>(std::max(1, pixels.height()))),
              .lamp = vec4(CubeWorld::lamp(), 0),
              .pieces = {}};
  std::ranges::transform(
      world.pieces(), block.pieces.begin(),
      [](const CubeWorld::Piece& piece) -> Block::Piece {
        return {.at = vec4(piece.at, piece.size * piece.shown()),
                .turn = {piece.turn.x(), piece.turn.y(), piece.turn.z(),
                         piece.turn.scalar()},
                .color = vec4(piece.color, piece.round ? 1.0F : 0.0F)};
      });
  return block;
}

QByteArray sourceOf(const QString& name) {
  QFile file(QStringLiteral(":/shaders/cube_") + name +
             QStringLiteral(".glsl"));
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/** A uniform block's buffer; made and gone with the context current. */
class BlockBuffer {
 public:
  BlockBuffer() = default;
  ~BlockBuffer() {
    if (id_ != 0) glDeleteBuffers(1, &id_);
  }
  BlockBuffer(const BlockBuffer&) = delete;
  BlockBuffer& operator=(const BlockBuffer&) = delete;

  /** block, for the draws after this. */
  void show(const Block& block) {
    if (id_ == 0) glGenBuffers(1, &id_);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, id_);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(block), &block, GL_STREAM_DRAW);
  }
  static void hide() { glBindBufferBase(GL_UNIFORM_BUFFER, 0, 0); }

 private:
  GLuint id_ = 0;
};

/** The GL side, on the render thread and in Qt's context. */
class CubeRenderer final : public QQuickFramebufferObject::Renderer {
 public:
  QOpenGLFramebufferObject* createFramebufferObject(
      const QSize& size) override {
    QOpenGLFramebufferObjectFormat format;
    format.setAttachment(QOpenGLFramebufferObject::Depth);
    format.setSamples(kSamples);
    // Qt owns it from here on.
    return std::make_unique<QOpenGLFramebufferObject>(size, format).release();
  }

  void synchronize(QQuickFramebufferObject* item) override {
    // Its createRenderer() is the only one to make this.
    auto* const view = static_cast<CubeView*>(item);
    const CubeWorld& world = view->now(refused_);
    block_ = blockOf(world, framebufferObject()->size());
  }

  void render() override {
    if (!made_ && !refused_) make();
    if (!made_) return;
    const QSize size = framebufferObject()->size();
    glViewport(0, 0, size.width(), size.height());
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);

    const QOpenGLVertexArrayObject::Binder no_attributes(&no_attributes_);
    block_buffer_.show(block_);

    ground_.bind();
    glDrawArrays(GL_TRIANGLES, 0, 3);
    cube_.bind();
    glDrawArrays(GL_TRIANGLES, 0, kCubeVertices);

    // The shadows darken what the cube left; the texture stays opaque.
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    shadow_.bind();
    glDrawArraysInstanced(GL_TRIANGLES, 0, kPieceVertices, CubeWorld::kPieces);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    piece_.bind();
    glDrawArraysInstanced(GL_TRIANGLES, 0, kPieceVertices, CubeWorld::kPieces);
    piece_.release();
    glDisable(GL_DEPTH_TEST);
    BlockBuffer::hide();
    update();  // The next frame: it never stands still.
  }

 private:
  void make() {
    made_ = no_attributes_.create() &&
            link(ground_, QStringLiteral("ground")) &&
            link(cube_, QStringLiteral("cube")) &&
            link(shadow_, QStringLiteral("shadow")) &&
            link(piece_, QStringLiteral("piece"));
    if (made_) return;
    owl::core::applog::warning(owl::core::applog::kUi, "cube: not drawn: {}",
                               why_);
    refused_ = true;
    update();  // So that synchronize() says it.
  }

  bool link(QOpenGLShaderProgram& program, const QString& name) {
    const QByteArray world = sourceOf(QStringLiteral("world"));
    const bool linked =
        program.addShaderFromSourceCode(
            QOpenGLShader::Vertex,
            world + sourceOf(name + QStringLiteral(".vert"))) &&
        program.addShaderFromSourceCode(
            QOpenGLShader::Fragment,
            world + sourceOf(name + QStringLiteral(".frag"))) &&
        program.link();
    if (!linked) {
      why_ = name + QStringLiteral(": ") + program.log();
      return false;
    }
    const GLuint at = glGetUniformBlockIndex(program.programId(), "World");
    if (at != GL_INVALID_INDEX) {
      glUniformBlockBinding(program.programId(), at, 0);
    }
    return true;
  }

  Block block_{};
  QOpenGLShaderProgram ground_;
  QOpenGLShaderProgram cube_;
  QOpenGLShaderProgram shadow_;
  QOpenGLShaderProgram piece_;
  BlockBuffer block_buffer_;
  /** GL ES 3 draws from one even with no attribute. */
  QOpenGLVertexArrayObject no_attributes_;
  QString why_;
  bool made_ = false;
  bool refused_ = false;
};

}  // namespace

CubeView::CubeView(QQuickItem* parent)
    : QQuickFramebufferObject(parent),
      world_(QRandomGenerator::global()->generate()) {}

QQuickFramebufferObject::Renderer* CubeView::createRenderer() const {
  // Qt owns it from here on.
  return std::make_unique<CubeRenderer>().release();
}

void CubeView::grab() { world_.grab(); }

void CubeView::letGo() { world_.letGo(); }

void CubeView::turnBy(qreal x, qreal y) { world_.turnBy({x, y}); }

void CubeView::pinchBy(qreal scale, qreal degrees) {
  world_.pinchBy(scale, degrees);
}

const CubeWorld& CubeView::now(bool refused) {
  if (refused) giveUp();
  world_.setView(size());
  const float seconds =
      clock_.isValid() ? static_cast<float>(clock_.nsecsElapsed()) * 1e-9F : 0;
  clock_.start();
  world_.step(seconds);
  return world_;
}

void CubeView::giveUp() {
  if (broken_) return;
  broken_ = true;
  QMetaObject::invokeMethod(this, &CubeView::brokenChanged,
                            Qt::QueuedConnection);
}

QSGNode* CubeView::updatePaintNode(QSGNode* old, UpdatePaintNodeData* data) {
  if (window()->rendererInterface()->graphicsApi() !=
      QSGRendererInterface::OpenGL) {
    giveUp();
    delete old;
    return nullptr;
  }
  return QQuickFramebufferObject::updatePaintNode(old, data);
}

}  // namespace owl::presentation::demo

#include "moc_cubeview.cpp"  // IWYU pragma: keep

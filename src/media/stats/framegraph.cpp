// SPDX-License-Identifier: BSD-3-Clause

#include "framegraph.h"

#include <GLES3/gl32.h>
#include <owl/gl/gl.h>

#include <QColor>
#include <QCoreApplication>
#include <QFile>
#include <QIODevice>
#include <QMatrix4x4>
#include <QMetaObject>
#include <QRect>
#include <QSGRenderNode>
#include <QSGRendererInterface>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "applogcalls.h"
#include "gpuformats.h"

namespace owl::media::stats {

namespace {

using Pipeline = owl::gl::pipeline<owl::gl::kind::graphics>;
using Vec4 = std::array<float, 4>;

/** framegraph.*.gles's Push, by std140. */
struct Push {
  std::array<float, 16> clip_from_item;
  Vec4 ground;
  Vec4 light;
  Vec4 edge;
  Vec4 bar;
  Vec4 late;
  Vec4 line;
  Vec4 graph;
  Vec4 times;
  std::array<float, 2> size;
  float radius;
  float light_reach;
};
static_assert(sizeof(Push) == 208);

/** The bars' ms, four to a vec4 (framegraph.frag.gles's Stayed). */
using Bars = std::array<float, FrameStats::kKept>;
static_assert(sizeof(Bars) == 480);

/** The graph's height when the video's rate is unknown. */
constexpr float kUnknownTopMs = 100;
/** The two triangles over the item. */
constexpr std::uint32_t kVertices = 6;

/** What the item hands over, with the GUI thread waiting. */
struct Look {
  QSizeF size;
  QRectF graph;
  std::array<QColor, 6> colors; /**< As in Push, from ground on. */
  qreal radius = 0;
};

/** color premultiplied, as Qt's own blending wants it, and as opacity says. */
Vec4 premultiplied(const QColor& color, float opacity) {
  const float alpha = color.alphaF() * opacity;
  return {color.redF() * alpha, color.greenF() * alpha, color.blueF() * alpha,
          alpha};
}

/** The text of the shader name, or empty. */
std::string sourceOf(const QString& name) {
  QFile file(QStringLiteral(":/shaders/") + name);
  if (!file.open(QIODevice::ReadOnly)) return {};
  return file.readAll().toStdString();
}

/**
 * The drawing, on the render thread and in Qt's own context: GL's commands
 * among the scene graph's.
 */
class GraphNode final : public QSGRenderNode {
 public:
  explicit GraphNode(std::function<void()> refused)
      : refused_(std::move(refused)) {}
  ~GraphNode() override { releaseResources(); }
  GraphNode(const GraphNode&) = delete;
  GraphNode& operator=(const GraphNode&) = delete;

  void set(const Look& look, std::shared_ptr<const FrameStats> frames) {
    look_ = look;
    frames_ = std::move(frames);
    markDirty(DirtyMaterial);
  }

  void render(const RenderState* state) override {
    if (!made_ && !failed_) {
      auto made = make();
      if (!made) return fail(made.error());
      made_.emplace(std::move(*made));
    }
    if (!made_ || look_.size.isEmpty()) return;
    // The clip of an ancestor comes as a scissor; nothing here uses the rest.
    const QRect clip = state->scissorRect();
    glScissor(clip.x(), clip.y(), clip.width(), clip.height());
    (state->scissorEnabled() ? glEnable : glDisable)(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    // Qt's viewport, whatever it draws into.
    std::array<GLint, 4> viewport{};
    glGetIntegerv(GL_VIEWPORT, viewport.data());

    const FrameStats::Graph graph =
        frames_ ? frames_->graph() : FrameStats::Graph{};
    const Bars newest_last = bars(graph);
    made_->bars.update(std::as_bytes(std::span(newest_last)));
    const auto drawn =
        owl::gl::use(made_->pipeline)
            .bind("stayed", made_->bars)
            .push(push(*state->projectionMatrix() * *matrix(), graph))
            .viewport(static_cast<std::uint32_t>(viewport[2]),
                      static_cast<std::uint32_t>(viewport[3]))
            .draw(kVertices);
    if (!drawn) fail(drawn.error());
  }

  /** The context goes, or the node does: GL's objects with it. */
  void releaseResources() override { made_.reset(); }

  StateFlags changedStates() const override {
    return DepthState | StencilState | ScissorState | ColorState | BlendState |
           CullState | ViewportState | RenderTargetState;
  }
  RenderingFlags flags() const override { return BoundedRectRendering; }
  QRectF rect() const override { return {QPointF(), look_.size}; }

 private:
  struct Made {
    Pipeline pipeline;
    owl::gl::Buffer bars;
  };

  static owl::gl::Result<Made> make() {
    if (!owl::media::thumbs::gpuformats::gl()) {
      return std::unexpected(owl::gl::Error{.kind = owl::gl::ErrorKind::Missing,
                                            .message = "no GLES 3.2 here"});
    }
    auto vertex = owl::gl::shader<owl::gl::Stage::vertex>::from_text(
        sourceOf(QStringLiteral("framegraph.vert.gles")), "framegraph.vert");
    if (!vertex) return std::unexpected(vertex.error());
    auto fragment = owl::gl::shader<owl::gl::Stage::fragment>::from_text(
        sourceOf(QStringLiteral("framegraph.frag.gles")), "framegraph.frag");
    if (!fragment) return std::unexpected(fragment.error());
    auto pipeline = Pipeline::create({.vertex = std::move(*vertex),
                                      .fragment = std::move(*fragment),
                                      .state = {.blend = true},
                                      .name = "framegraph"});
    if (!pipeline) return std::unexpected(pipeline.error());
    auto bars = owl::gl::Buffer::create(
        {.size = sizeof(Bars), .usage = owl::gl::Usage::uniform});
    if (!bars) return std::unexpected(bars.error());
    return Made{.pipeline = std::move(*pipeline), .bars = std::move(*bars)};
  }

  void fail(const owl::gl::Error& error) {
    owl::core::applog::warning(owl::core::applog::kMedia,
                               "statistics: no graph: {}", error.message);
    failed_ = true;
    made_.reset();
    refused_();
  }

  /** The frames' times against the right edge, the newest last. */
  static Bars bars(const FrameStats::Graph& graph) {
    Bars bars{};
    std::ranges::copy_n(graph.ms.begin(), graph.count,
                        bars.end() - graph.count);
    return bars;
  }

  Push push(const QMatrix4x4& clip_from_item,
            const FrameStats::Graph& graph) const {
    const auto opacity = static_cast<float>(inheritedOpacity());
    const auto color = [&](std::size_t at) {
      return premultiplied(look_.colors[at], opacity);
    };
    // Room over the line for a frame that was late, and by how much.
    const float top = std::max(2 * graph.target_ms, 1.5F * graph.late_ms);
    Push push{.clip_from_item = {},
              .ground = color(0),
              .light = color(1),
              .edge = color(2),
              .bar = color(3),
              .late = color(4),
              .line = color(5),
              .graph = {static_cast<float>(look_.graph.x()),
                        static_cast<float>(look_.graph.y()),
                        static_cast<float>(look_.graph.width()),
                        static_cast<float>(look_.graph.height())},
              .times = {top > 0 ? top : kUnknownTopMs, graph.target_ms,
                        graph.late_ms > 0 ? graph.late_ms : kNeverLate,
                        static_cast<float>(FrameStats::kKept)},
              .size = {static_cast<float>(look_.size.width()),
                       static_cast<float>(look_.size.height())},
              .radius = static_cast<float>(look_.radius),
              .light_reach = static_cast<float>(
                  std::hypot(look_.size.width(), look_.size.height()))};
    std::ranges::copy_n(clip_from_item.constData(), 16,
                        push.clip_from_item.begin());
    return push;
  }

  static constexpr float kNeverLate = 1e9F;

  std::function<void()> refused_;
  std::optional<Made> made_;
  bool failed_ = false;
  Look look_;
  std::shared_ptr<const FrameStats> frames_;
};

}  // namespace

FrameGraph::FrameGraph(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
}

void FrameGraph::setStats(VideoStats* stats) {
  if (stats == stats_) return;
  stats_ = stats;
  update();
  emit statsChanged();
}

void FrameGraph::setDraw(owl::presentation::style::DrawStats* draw) {
  if (draw == draw_) return;
  if (draw_) disconnect(draw_, nullptr, this, nullptr);
  draw_ = draw;
  if (draw_) {
    connect(draw_, &owl::presentation::style::DrawStats::styleChanged, this,
            &FrameGraph::update);
  }
  update();
  emit drawChanged();
}

void FrameGraph::setGraphArea(const QRectF& area) {
  if (area == graph_area_) return;
  graph_area_ = area;
  update();
  emit graphAreaChanged();
}

void FrameGraph::itemChange(ItemChange change, const ItemChangeData& value) {
  if (change == ItemSceneChange) {
    if (value.window != nullptr) {
      // Which API draws is only sure once it does.
      connect(value.window, &QQuickWindow::sceneGraphInitialized, this,
              &FrameGraph::findOut, Qt::QueuedConnection);
    }
    QMetaObject::invokeMethod(this, &FrameGraph::findOut, Qt::QueuedConnection);
  }
  QQuickItem::itemChange(change, value);
}

void FrameGraph::findOut() {
  const bool drawn = !refused_ && window() != nullptr &&
                     window()->rendererInterface()->graphicsApi() ==
                         QSGRendererInterface::OpenGL;
  if (drawn == drawn_) return;
  drawn_ = drawn;
  update();
  emit drawnChanged();
}

QSGNode* FrameGraph::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
  if (!drawn_ || !stats_ || !draw_) {
    delete old;
    return nullptr;
  }
  auto* node = static_cast<GraphNode*>(old);
  if (node == nullptr) {
    // From the render thread, long after this: only what outlives both.
    node = new GraphNode([self = QPointer<FrameGraph>(this)] {
      QMetaObject::invokeMethod(
          QCoreApplication::instance(),
          [self] {
            if (!self) return;
            self->refused_ = true;
            self->findOut();
          },
          Qt::QueuedConnection);
    });
  }
  node->set(
      {.size = size(),
       .graph = graph_area_,
       .colors = {draw_->ground(), draw_->lightColor(), draw_->edgeColor(),
                  draw_->barColor(), draw_->lateColor(), draw_->lineColor()},
       .radius = draw_->radius()},
      stats_->frames());
  return node;
}

}  // namespace owl::media::stats

#include "moc_framegraph.cpp"  // IWYU pragma: keep

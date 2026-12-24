// SPDX-License-Identifier: BSD-3-Clause

#include "gputimer.h"

#include <GLES2/gl2ext.h>

#include <QOpenGLContext>
#include <bit>
#include <utility>

#include "applogcalls.h"

namespace owl::media::stats {

namespace {

constexpr double kNsPerMs = 1e6;

/** Whether this context times what it draws. */
bool hasTimer(const QOpenGLContext* context) {
  if (context->isOpenGLES())
    return context->hasExtension("GL_EXT_disjoint_timer_query");
  constexpr std::pair kCoreSince{3, 3};
  return context->format().version() >= kCoreSince ||
         context->hasExtension("GL_ARB_timer_query");
}

}  // namespace

GpuTimer::GpuTimer(QQuickWindow* window) : QObject(window), window_(window) {
  // Direct: the render thread's signals, handled there.
  connect(window, &QQuickWindow::afterSynchronizing, this,
          &GpuTimer::frameBegins, Qt::DirectConnection);
  connect(window, &QQuickWindow::afterRenderPassRecording, this,
          &GpuTimer::frameEnds, Qt::DirectConnection);
  connect(window, &QQuickWindow::sceneGraphInvalidated, this,
          &GpuTimer::release, Qt::DirectConnection);
}

void GpuTimer::setOn(bool on) {
  if (on) static_cast<void>(takeMean());  // What was timed long ago.
  on_ = on;
}

std::optional<double> GpuTimer::takeMean() {
  const owl::core::MutexLocker lock(&mutex_);
  if (frames_ == 0) return std::nullopt;
  const double mean = sum_ms_ / frames_;
  sum_ms_ = 0;
  frames_ = 0;
  return mean;
}

QString GpuTimer::renderer() const {
  const owl::core::MutexLocker lock(&mutex_);
  return renderer_;
}

bool GpuTimer::start(const QOpenGLContext* context) {
  {
    // GLES's own function: GLubyte is an unsigned char, the text is ASCII
    const auto* const name =
        std::bit_cast<const char*>(glGetString(GL_RENDERER));
    const owl::core::MutexLocker lock(&mutex_);
    renderer_ = QString::fromLatin1(name);
  }
  if (!hasTimer(context)) {
    owl::core::applog::info(owl::core::applog::kMedia,
                            "statistics: no timer on this GPU");
    return false;
  }
  glGenQueries(static_cast<GLsizei>(queries_.size()), queries_.data());
  pending_ = {};
  next_ = 0;
  return true;
}

void GpuTimer::frameBegins() {
  if (!on_) {
    if (started_) release();
    return;
  }
  if (refused_) return;
  const QOpenGLContext* const context = QOpenGLContext::currentContext();
  if (context == nullptr) return;
  if (!started_) {
    started_ = start(context);
    refused_ = !started_;
    if (refused_) return;
  }
  // A frame Qt gave up halfway: its query ends here, unread.
  if (timing_) glEndQuery(GL_TIME_ELAPSED_EXT);
  timing_ = false;
  collect();
  // The GPU is this many frames behind: this one goes untimed.
  if (pending_[next_]) return;
  glBeginQuery(GL_TIME_ELAPSED_EXT, queries_[next_]);
  timing_ = true;
}

void GpuTimer::frameEnds() {
  if (!timing_ || !window_) return;
  // Qt keeps its commands for the frame's end, right before the swap: they go
  // to GL now, so the timer ends after them and before the wait for the screen.
  window_->beginExternalCommands();
  glEndQuery(GL_TIME_ELAPSED_EXT);
  window_->endExternalCommands();
  pending_[next_] = true;
  next_ = (next_ + 1) % queries_.size();
  timing_ = false;
}

void GpuTimer::collect() {
  // The GPU changed its clock meanwhile: what it counted means nothing. Only
  // GLES says so.
  GLint disjoint = 0;
  if (QOpenGLContext::currentContext()->isOpenGLES())
    glGetIntegerv(GL_GPU_DISJOINT_EXT, &disjoint);
  for (std::size_t i = 0; i < queries_.size(); ++i) {
    if (!pending_[i]) continue;
    GLuint ready = 0;
    glGetQueryObjectuiv(queries_[i], GL_QUERY_RESULT_AVAILABLE, &ready);
    if (ready == 0) continue;
    GLuint ns = 0;  // 32 bits: up to 4 s.
    glGetQueryObjectuiv(queries_[i], GL_QUERY_RESULT, &ns);
    pending_[i] = false;
    if (disjoint != 0) continue;
    const owl::core::MutexLocker lock(&mutex_);
    sum_ms_ += static_cast<double>(ns) / kNsPerMs;
    ++frames_;
  }
}

void GpuTimer::release() {
  if (!started_) return;
  if (QOpenGLContext::currentContext() != nullptr) {
    if (timing_) glEndQuery(GL_TIME_ELAPSED_EXT);
    glDeleteQueries(static_cast<GLsizei>(queries_.size()), queries_.data());
  }
  queries_ = {};
  started_ = false;
  timing_ = false;
}

}  // namespace owl::media::stats

#include "moc_gputimer.cpp"  // IWYU pragma: keep

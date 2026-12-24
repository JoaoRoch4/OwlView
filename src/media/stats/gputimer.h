// SPDX-License-Identifier: BSD-3-Clause

#ifndef GPUTIMER_H
#define GPUTIMER_H

#include <GLES3/gl32.h>

#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QString>
#include <QtTypes>
#include <array>
#include <atomic>
#include <cstddef>
#include <optional>

#include "threadsafety.h"

class QOpenGLContext;

namespace owl::media::stats {

/**
 * How long the window's GPU works on each frame, by GL's own timer
 * (GL_TIME_ELAPSED: GLES's EXT_disjoint_timer_query, which Adreno has): all
 * Qt Quick draws in it, the video too, and not the wait for the screen. The
 * answer comes some frames later and is never waited for. The GPU's load in %
 * is not an app's to read on Android; this is.
 *
 * It works on the render thread, by the window's signals, only while on():
 * switched off it is one atomic read per frame. Without GL, or a driver
 * without the timer, it says nothing.
 */
class GpuTimer : public QObject {
  Q_OBJECT

 public:
  /** The window's child: it goes with it. On the GUI thread. */
  explicit GpuTimer(QQuickWindow* window);

  void setOn(bool on);

  /**
   * The mean of the frames timed since the last call, in ms; nothing without
   * any.
   */
  std::optional<double> takeMean();
  /** The GPU's name, as its driver says it; empty until a frame was drawn. */
  QString renderer() const;

 private:
  /** Frames on their way through the GPU at once, at most. */
  static constexpr std::size_t kQueries = 4;

  // On the render thread, its context current.
  void frameBegins();
  void frameEnds();
  void release();
  bool start(const QOpenGLContext* context);
  void collect();

  std::atomic<bool> on_ = false;

  // The render thread's own.
  std::array<GLuint, kQueries> queries_{};
  std::array<bool, kQueries> pending_{};
  std::size_t next_ = 0;
  bool started_ = false;
  bool refused_ = false; /**< No timer here: not asked again. */
  bool timing_ = false;  /**< Between a frame's begin and its end. */

  QPointer<QQuickWindow> window_;

  mutable owl::core::Mutex mutex_;
  double sum_ms_ OWL_GUARDED_BY(mutex_) = 0;
  int frames_ OWL_GUARDED_BY(mutex_) = 0;
  QString renderer_ OWL_GUARDED_BY(mutex_);
};

}  // namespace owl::media::stats

#endif  // GPUTIMER_H

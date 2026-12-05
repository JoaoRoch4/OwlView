// SPDX-License-Identifier: BSD-3-Clause

#include "framehint.h"

#include <QScreen>

#include "framepacing.h"

#ifdef Q_OS_ANDROID
#include <android/performance_hint.h>
#include <unistd.h>

#include <array>
#include <cstdint>
#endif

namespace owl::android::screen {

FrameHint::FrameHint(QQuickWindow* window)
    : QObject(window),
      window_(window),
      budget_ns_(owl::media::playback::framepacing::frameBudgetNs(0)) {
#ifdef Q_OS_ANDROID
  gui_tid_ = gettid();
  // Direct: the render thread's signals, handled there.
  connect(window, &QQuickWindow::beforeSynchronizing, this,
          &FrameHint::frameStarted, Qt::DirectConnection);
  connect(window, &QQuickWindow::frameSwapped, this, &FrameHint::frameSwapped,
          Qt::DirectConnection);
  connect(window, &QQuickWindow::sceneGraphInvalidated, this,
          &FrameHint::closeSession, Qt::DirectConnection);
  connect(window, &QWindow::screenChanged, this, &FrameHint::watchScreen);
  watchScreen();
#endif
}

FrameHint::~FrameHint() { closeSession(); }

void FrameHint::watchScreen() {
  disconnect(screen_connection_);
  const QScreen* screen = window_ ? window_->screen() : nullptr;
  if (!screen) return;
  const auto update = [this, screen] {
    budget_ns_ =
        owl::media::playback::framepacing::frameBudgetNs(screen->refreshRate());
  };
  // ScreenRate switches the display's mode while a video plays alone.
  screen_connection_ =
      connect(screen, &QScreen::refreshRateChanged, this, update);
  update();
}

void FrameHint::frameStarted() {
#ifdef Q_OS_ANDROID
  if (!session_ && !unavailable_) {
    APerformanceHintManager* manager = APerformanceHint_getManager();
    const std::array<int32_t, 2> threads{static_cast<int32_t>(gettid()),
                                         static_cast<int32_t>(gui_tid_)};
    session_budget_ns_ = budget_ns_;
    session_ = manager ? APerformanceHint_createSession(manager, threads.data(),
                                                        threads.size(),
                                                        session_budget_ns_)
                       : nullptr;
    unavailable_ = session_ == nullptr;
  }
  frame_.start();
#endif
}

void FrameHint::frameSwapped() {
#ifdef Q_OS_ANDROID
  if (!session_ || !frame_.isValid()) return;
  const qint64 budget = budget_ns_;
  if (budget != session_budget_ns_) {
    APerformanceHint_updateTargetWorkDuration(session_, budget);
    session_budget_ns_ = budget;
  }
  const qint64 took = frame_.nsecsElapsed();
  if (took > 0) APerformanceHint_reportActualWorkDuration(session_, took);
  frame_.invalidate();
#endif
}

void FrameHint::closeSession() {
#ifdef Q_OS_ANDROID
  if (session_) APerformanceHint_closeSession(session_);
  session_ = nullptr;
  frame_.invalidate();
#endif
}

}  // namespace owl::android::screen

#include "moc_framehint.cpp"  // IWYU pragma: keep

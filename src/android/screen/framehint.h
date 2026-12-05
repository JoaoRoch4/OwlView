// SPDX-License-Identifier: BSD-3-Clause

#ifndef FRAMEHINT_H
#define FRAMEHINT_H

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <atomic>

struct APerformanceHintSession;

namespace owl::android::screen {

/**
 * Android's performance hints for the window's frames (ADPF, the user's
 * request of 2026-11-16, a little more performance): a hint session over
 * the render thread and the GUI thread, told how long each frame took
 * against one refresh of the screen (framepacing::frameBudgetNs), so the
 * kernel raises the clocks before a frame is late instead of after. A frame
 * is timed on the render thread from beforeSynchronizing to frameSwapped.
 * The NDK's APerformanceHint (Android 13+), no permission. Off Android, or
 * where the phone gives no session, nothing.
 */
class FrameHint : public QObject {
  Q_OBJECT

 public:
  /** The window's child: it goes with it. */
  explicit FrameHint(QQuickWindow* window);
  ~FrameHint() override;

 private:
  /** On the render thread. */
  void frameStarted();
  void frameSwapped();
  void closeSession();
  /** On the GUI thread: the screen's refresh, as a frame's budget. */
  void watchScreen();

  QPointer<QQuickWindow> window_;
  QMetaObject::Connection screen_connection_;
  std::atomic<qint64> budget_ns_;
  int gui_tid_ = 0;
  /** The render thread's own. */
  QElapsedTimer frame_;
  qint64 session_budget_ns_ = 0;
  APerformanceHintSession* session_ = nullptr;
  bool unavailable_ = false; /**< The phone gave no session: not asked again. */
};

}  // namespace owl::android::screen

#endif  // FRAMEHINT_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEMORYCARE_H
#define MEMORYCARE_H

#include <qqmlregistration.h>

#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>

namespace owl::presentation::ui {

/**
 * Gives memory back once a drawer has closed (the user's request,
 * 2026-10-18), as the Image Board Helper frees what left the screen. The
 * drawer's list already dropped its rows, delegates and pictures
 * (TileLayout.active); this then releases what Qt and the C library still
 * hold for them: the scene graph's cached graphics resources
 * (QQuickWindow::releaseResources), the QML heap's garbage, Qt's pixmap cache,
 * and the freed pages of the heap, which bionic keeps until asked
 * (mallopt M_PURGE_ALL; glibc: malloc_trim). A moment after the close, so
 * opening it again right away costs nothing. The resident memory before and
 * after goes to the log. The same, at once, when the app goes to the
 * background.
 */
class MemoryCare : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  explicit MemoryCare(QObject* parent = nullptr);

  /**
   * The window whose resources go back when the app leaves the screen;
   * Main.qml calls it at start, which also creates this singleton.
   */
  Q_INVOKABLE void watch(QQuickWindow* window) { window_ = window; }
  /** A drawer of window closed: memory given back in a moment. */
  Q_INVOKABLE void release(QQuickWindow* window);

 private:
  void releaseNow();

  QPointer<QQuickWindow> window_;
  QTimer timer_;
};

}  // namespace owl::presentation::ui

#endif  // MEMORYCARE_H

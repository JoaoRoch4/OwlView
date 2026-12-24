// SPDX-License-Identifier: BSD-3-Clause

#ifndef MEMORYCARE_H
#define MEMORYCARE_H

#include <owl/async/worker.h>
#include <qqmlregistration.h>

#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>
#include <atomic>
#include <thread>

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
 *
 * Only what Qt wants on the GUI thread runs there (the scene graph, the
 * QML heap, the pixmap cache); the heap's pages, the resident figures and
 * the virtual memory's dump (memorydump: `/proc/self/smaps` as MessagePack
 * in dumpFolder(), the newest 10) go on its owl::async::Worker (the user,
 * 2026-12-14: "Da pra otimizar esse memory care com a stl", "criar um dump
 * de memoria virtual em bin com o reflect").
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
  /**
   * The same now, asked for in Settings (the user's AutorTodo: "botão de
   * limpar a memória no app"); freed() says what came of it.
   */
  Q_INVOKABLE void freeNow(QQuickWindow* window);
  /** Where the dumps go: `memory/` in the app's local data. */
  static QString dumpFolder();
  /** Tests: waits for what the worker has to do. */
  void flush() { heap_.flush(); }
  /** Tests: how many releases the worker finished. */
  int releases() const { return releases_.load(); }
  /** Tests: the last release's heap and dump ran off the GUI thread. */
  bool releasedOffTheGuiThread() const { return off_gui_.load(); }

 signals:
  /** A release finished: the resident memory before and after it, in MB. */
  void freed(int before, int after);

 private:
  /**
   * reason: a literal (`closed`, `background`, `asked`), named in the log and
   * dump.
   */
  void releaseNow(const char* reason);

  QPointer<QQuickWindow> window_;
  QTimer timer_;
  const std::thread::id gui_thread_ = std::this_thread::get_id();
  std::atomic<int> releases_{0};
  std::atomic<bool> off_gui_{false};
  /** The heap's pages and the dump; last, so it joins before the rest goes. */
  owl::async::Worker heap_{"heap trim"};
};

}  // namespace owl::presentation::ui

#endif  // MEMORYCARE_H

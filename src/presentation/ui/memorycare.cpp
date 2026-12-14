// SPDX-License-Identifier: BSD-3-Clause

#include "memorycare.h"

#include <malloc.h>
#include <unistd.h>

#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QJSEngine>
#include <QList>
#include <QPixmapCache>
#include <QQmlEngine>

#include "addresses.h"
#include "applogcalls.h"

namespace owl::presentation::ui {

namespace {

/** Long enough that a drawer opened again at once finds its pictures cached. */
constexpr int kDelayMs = 1500;

/** The process's resident memory in MB, from /proc/self/statm. */
qint64 residentMb() {
  QFile statm(QStringLiteral(OWL_PROC_STATM));
  if (!statm.open(QIODevice::ReadOnly)) return -1;
  const QList<QByteArray> fields = statm.readAll().split(' ');
  if (fields.size() < 2) return -1;
  return fields.at(1).toLongLong() * sysconf(_SC_PAGESIZE) /
         (qlonglong{1024} * 1024);
}

/** Hands the heap's freed pages back to the system. */
void purgeHeap() {
#if defined(__BIONIC__)
#if __ANDROID_API__ < 26
  // Termux's own builds target API 24, whose headers hide mallopt.
  return;
#else
#if defined(M_PURGE_ALL)
  // Android 14+: every arena; older ones say no, and M_PURGE does the rest.
  if (mallopt(M_PURGE_ALL, 0) == 1) return;
#endif
  mallopt(M_PURGE, 0);
#endif
#elif defined(__GLIBC__)
  malloc_trim(0);
#endif
}

}  // namespace

MemoryCare::MemoryCare(QObject* parent) : QObject(parent) {
  timer_.setSingleShot(true);
  timer_.setInterval(kDelayMs);
  connect(&timer_, &QTimer::timeout, this, &MemoryCare::releaseNow);
  // In the background too, at once: ColorOS kills the background apps that
  // hold the most (exit-info's "o-kill", 443 MB resident, 2026-10-18).
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationHidden &&
                state != Qt::ApplicationSuspended) {
              return;
            }
            timer_.stop();
            releaseNow();
          });
}

void MemoryCare::release(QQuickWindow* window) {
  window_ = window;
  timer_.start();
}

void MemoryCare::releaseNow() {
  QElapsedTimer clock;
  clock.start();
  const qint64 before = residentMb();
  if (window_) {
    window_->releaseResources();
    if (QQmlEngine* engine = qmlEngine(window_)) engine->collectGarbage();
  }
  QPixmapCache::clear();
  purgeHeap();
  owl::core::applog::info(owl::core::applog::kUi,
                          "memory: released, resident {} MB -> {} MB ({} ms)",
                          before, residentMb(), clock.elapsed());
}

}  // namespace owl::presentation::ui

#include "moc_memorycare.cpp"  // IWYU pragma: keep

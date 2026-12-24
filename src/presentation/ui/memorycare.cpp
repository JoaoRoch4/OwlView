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
#include <QStandardPaths>
#include <string>

#include "applogcalls.h"
#include "memorydump.h"
#include "pathaddresses.h"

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
  connect(&timer_, &QTimer::timeout, this, [this] { releaseNow("closed"); });
  // In the background too, at once: ColorOS kills the background apps that
  // hold the most (exit-info's "o-kill", 443 MB resident, 2026-10-18).
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationHidden &&
                state != Qt::ApplicationSuspended) {
              return;
            }
            timer_.stop();
            releaseNow("background");
          });
}

void MemoryCare::release(QQuickWindow* window) {
  window_ = window;
  timer_.start();
}

void MemoryCare::freeNow(QQuickWindow* window) {
  window_ = window;
  timer_.stop();
  releaseNow("asked");
}

QString MemoryCare::dumpFolder() {
  return QStandardPaths::writableLocation(
             QStandardPaths::AppLocalDataLocation) +
         QStringLiteral("/memory");
}

void MemoryCare::releaseNow(const char* reason) {
  QElapsedTimer clock;
  clock.start();
  // What Qt wants on its own thread.
  if (window_) {
    window_->releaseResources();
    if (QQmlEngine* engine = qmlEngine(window_)) engine->collectGarbage();
  }
  QPixmapCache::clear();
  const qint64 gui_ms = clock.elapsed();
  // The rest off it: purging an arena and reading smaps take milliseconds.
  heap_.post([this, folder = dumpFolder(), reason, gui_ms] {
    QElapsedTimer heap_clock;
    heap_clock.start();
    const qint64 before = residentMb();
    purgeHeap();
    const qint64 after = residentMb();
    const auto dump = owl::core::memorydump::take(reason);
    const QString file = owl::core::memorydump::save(folder, dump);
    std::string most;
    for (const auto& [path, kb] : owl::core::memorydump::topByRss(dump, 3)) {
      most += (most.empty() ? "" : ", ") + path + " " +
              std::to_string(kb / 1024) + " MB";
    }
    off_gui_ = std::this_thread::get_id() != gui_thread_;
    owl::core::applog::info(
        owl::core::applog::kUi,
        "memory: released ({}), resident {} MB -> {} MB (GUI {} ms, heap "
        "{} ms); most: {}; dump {}",
        reason, before, after, gui_ms, heap_clock.elapsed(), most, file);
    releases_.fetch_add(1);
    // heap_ joins before this object goes, so it is there to be told.
    QMetaObject::invokeMethod(
        this,
        [this, before, after] {
          emit freed(static_cast<int>(before), static_cast<int>(after));
        },
        Qt::QueuedConnection);
  });
}

}  // namespace owl::presentation::ui

#include "moc_memorycare.cpp"  // IWYU pragma: keep

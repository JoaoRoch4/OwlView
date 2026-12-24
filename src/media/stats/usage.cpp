// SPDX-License-Identifier: BSD-3-Clause

#include "usage.h"

#include <unistd.h>

#include <QFile>
#include <QIODevice>
#include <algorithm>
#include <chrono>
#include <ctime>

#include "pathaddresses.h"
#include "processor.h"

namespace owl::media::stats {

namespace {

constexpr qint64 kNsPerSecond = 1'000'000'000;
constexpr qint64 kBytesPerKb = 1024;

QByteArray contents(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/** The app's CPU time, every thread's, in ns. */
qint64 cpuTime() {
  timespec time{};
  if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &time) != 0) return 0;
  return time.tv_sec * kNsPerSecond + time.tv_nsec;
}

/** The app's resident memory in bytes: statm's second figure, in pages. */
qint64 residentBytes() {
  const QList<QByteArray> pages =
      contents(QStringLiteral(OWL_PROC_STATM)).split(' ');
  return pages.value(1).toLongLong() * sysconf(_SC_PAGESIZE);
}

}  // namespace

Usage readUsage() {
  const QByteArray meminfo = contents(QStringLiteral(OWL_MEMINFO));
  return {
      .at_ns = steadyNow(),
      .cpu_ns = cpuTime(),
      .cores = static_cast<int>(std::max(1L, sysconf(_SC_NPROCESSORS_ONLN))),
      .resident = residentBytes(),
      .free = memoryFigure(meminfo, "MemAvailable"),
      .total = memoryFigure(meminfo, "MemTotal"),
      .khz = owl::core::processor::speedsNow(),
      .battery = owl::android::app::battery(),
  };
}

qint64 steadyNow() {
  return std::chrono::steady_clock::now().time_since_epoch() /
         std::chrono::nanoseconds(1);
}

std::optional<double> cpuShare(const Usage& before, const Usage& now) {
  const qint64 went_by = now.at_ns - before.at_ns;
  if (went_by <= 0) return std::nullopt;
  const double share = static_cast<double>(now.cpu_ns - before.cpu_ns) /
                       static_cast<double>(went_by) / std::max(1, now.cores);
  return std::clamp(share, 0.0, 1.0);
}

qint64 memoryFigure(const QByteArray& meminfo, const QByteArray& name) {
  for (const QByteArray& line : meminfo.split('\n')) {
    if (!line.startsWith(name + ':')) continue;
    // "MemTotal:        5798216 kB"
    return line.mid(name.size() + 1)
               .trimmed()
               .split(' ')
               .value(0)
               .toLongLong() *
           kBytesPerKb;
  }
  return 0;
}

}  // namespace owl::media::stats

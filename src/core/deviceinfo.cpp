// SPDX-License-Identifier: BSD-3-Clause

#include "deviceinfo.h"

#include <QFile>
#include <QIODevice>
#include <QMap>
#include <QSysInfo>
#include <QtVersion>

#include "addresses.h"
#include "pathaddresses.h"
#include "threadsafety.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace owl::core::deviceinfo {

namespace {

/** More cores than any phone has: where the search for them ends. */
constexpr int kMostCores = 64;

/** The GPU's lines, from the render thread to whoever asks. */
struct Gpu {
  Mutex mutex;
  QStringList lines OWL_GUARDED_BY(mutex);
};

Gpu& gpu() {
  static Gpu state;
  return state;
}

/** A small file of the system's; empty when it can't be read. */
QByteArray contents(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QString cpuLine() {
  QList<qint64> top_khz;
  for (int core = 0; core < kMostCores; ++core) {
    // An offline core may have no speed: the others still count.
    const qint64 khz = contents(QStringLiteral(OWL_CPU_TOP_SPEED).arg(core))
                           .trimmed()
                           .toLongLong();
    if (khz > 0) top_khz.append(khz);
  }
  QStringList parts{QSysInfo::currentCpuArchitecture()};
  if (!top_khz.isEmpty()) parts.append(cores(top_khz));
  const QString features = cpuFeatures(contents(QStringLiteral(OWL_CPUINFO)));
  if (!features.isEmpty()) parts.append(features);
  return QStringLiteral("cpu: ") + parts.join(QStringLiteral(", "));
}

/** What the system says: DeviceInfo.kt on Android. */
QStringList systemLines() {
#ifdef Q_OS_ANDROID
  QJniEnvironment env;
  const QString said =
      QJniObject::callStaticObjectMethod(
          OWL_JNI_CLASS("DeviceInfo"), "lines",
          "(Landroid/content/Context;)Ljava/lang/String;",
          QNativeInterface::QAndroidApplication::context().object())
          .toString();
  if (env.checkAndClearExceptions()) {
    return {QStringLiteral("device: Android didn't say")};
  }
  return said.split(u'\n', Qt::SkipEmptyParts);
#else
  return {QStringLiteral("system: %1, kernel %2 %3")
              .arg(QSysInfo::prettyProductName(), QSysInfo::kernelType(),
                   QSysInfo::kernelVersion())};
#endif
}

}  // namespace

QStringList lines() {
  QStringList all = systemLines();
  all.append(cpuLine());
  all.append(QStringLiteral("qt: %1, built for %2")
                 .arg(QString::fromLatin1(qVersion()), QSysInfo::buildAbi()));
  Gpu& state = gpu();
  const MutexLocker lock(&state.mutex);
  return all + state.lines;
}

void setGpu(const QStringList& lines) {
  Gpu& state = gpu();
  const MutexLocker lock(&state.mutex);
  state.lines = lines;
}

QString cores(const QList<qint64>& top_khz) {
  QMap<qint64, int> clusters;
  for (const qint64 khz : top_khz) ++clusters[khz];
  QStringList parts;
  for (const auto& [khz, count] : clusters.asKeyValueRange()) {
    constexpr double kKhzPerGhz = 1e6;
    parts.prepend(QStringLiteral("%1 × %2 GHz")
                      .arg(count)
                      .arg(static_cast<double>(khz) / kKhzPerGhz, 0, 'f', 2));
  }
  return parts.join(QStringLiteral(" + "));
}

QString cpuFeatures(const QByteArray& cpuinfo) {
  const QList<QByteArray> all = cpuinfo.split('\n');
  for (const QByteArray& line : all) {
    // Each core repeats them.
    if (!line.startsWith("Features")) continue;
    return QString::fromLatin1(line.mid(line.indexOf(':') + 1).trimmed());
  }
  return {};
}

}  // namespace owl::core::deviceinfo

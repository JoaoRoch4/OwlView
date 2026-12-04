// SPDX-License-Identifier: BSD-3-Clause

#include "debuglog.h"

#include <QMutex>
#include <QMutexLocker>
#include <QTime>
#include <QtLogging>
#include <atomic>
#include <deque>

namespace owl::core::debuglog {

namespace {

struct Store {
  QMutex mutex; /**< Guards lines and next; never held while the earlier */
                /** handler runs, which may log again. */
  std::deque<Line> lines;
  qint64 next = 1;
  int capacity = 500;
};

Store& store() {
  static Store kept;
  return kept;
}

std::atomic<QtMessageHandler> earlier{nullptr};
std::atomic<bool> installed{false};

void handler(QtMsgType type, const QMessageLogContext& context,
             const QString& text) {
  {
    Store& kept = store();
    const QMutexLocker lock(&kept.mutex);
    kept.lines.push_back(Line{
        kept.next++,
        QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")), text});
    while (static_cast<int>(kept.lines.size()) > kept.capacity) {
      kept.lines.pop_front();
    }
  }
  if (const QtMessageHandler before = earlier.load()) {
    before(type, context, text);
  }
}

}  // namespace

void install(int capacity) {
  if (installed.exchange(true)) return;
  {
    Store& kept = store();
    const QMutexLocker lock(&kept.mutex);
    kept.capacity = capacity > 0 ? capacity : 1;
  }
  earlier = qInstallMessageHandler(handler);
}

QList<Line> since(qint64 seq) {
  Store& kept = store();
  const QMutexLocker lock(&kept.mutex);
  QList<Line> after;
  for (const Line& line : kept.lines) {
    if (line.seq > seq) after.append(line);
  }
  return after;
}

qint64 last() {
  Store& kept = store();
  const QMutexLocker lock(&kept.mutex);
  return kept.next - 1;
}

}  // namespace owl::core::debuglog

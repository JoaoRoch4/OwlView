// SPDX-License-Identifier: BSD-3-Clause

#include "logstream.h"

#include <QByteArray>
#include <QMetaObject>
#include <algorithm>

#include "applog.h"
#include "logfile.h"

namespace owl::connection::bridge {

LogStream::LogStream(QIODevice* out, qint64 since,
                     owl::core::applog::RingFeed& feed)
    : QObject(out),
      out_(out),
      feed_(feed),
      seen_(std::clamp<qint64>(since, 0, feed.ring().last())) {
  timer_.setSingleShot(true);
  timer_.setInterval(kGatherMs);
  connect(&timer_, &QTimer::timeout, this, &LogStream::pull);
  connect(out_, &QIODevice::bytesWritten, this, [this] {
    if (held_) pull();
  });
  feed_.listen(
      this,
      owl::core::applog::RingFeed::Notice::bind<&LogStream::linesCame>(*this));
  pull();  // What the ring holds already.
}

LogStream::~LogStream() {
  // From here on the log's thread queues nothing for this.
  feed_.stop(this);
}

void LogStream::linesCame() {
  if (!pending_.exchange(true)) {
    QMetaObject::invokeMethod(
        this, [this] { timer_.start(); }, Qt::QueuedConnection);
  }
}

void LogStream::pull() {
  pending_ = false;  // A line from now on queues another read.
  held_ = out_->bytesToWrite() > kBacklog;
  if (held_) return;
  const auto lines = feed_.ring().since(seen_);
  if (lines.isEmpty()) return;
  QByteArray text;
  if (const qint64 gone = lines.constFirst().seq - seen_ - 1; gone > 0) {
    text += "(" + QByteArray::number(gone) + " lines gone: the app keeps " +
            QByteArray::number(owl::core::applog::kRingLines) + ")\n";
  }
  for (const auto& line : lines) {
    text += owl::core::logfile::format(line.record).toUtf8() + '\n';
  }
  seen_ = lines.constLast().seq;
  out_->write(text);
}

}  // namespace owl::connection::bridge

#include "moc_logstream.cpp"  // IWYU pragma: keep

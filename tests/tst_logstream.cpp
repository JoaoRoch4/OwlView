// SPDX-License-Identifier: BSD-3-Clause

// The log on a connection (src/connection/bridge/logstream.h): the ring's
// lines, then each new one; a reader that stops holds them back, and is told
// how many the ring let go meanwhile.

#include <owl/external/qt/log/ring.h>

#include <QByteArray>
#include <QIODevice>
#include <QList>
#include <QTest>
#include <memory>

#include "logstream.h"
#include "ringfeed.h"

namespace {

namespace qlog = owl::external::qt::log;
using owl::connection::bridge::LogStream;

/** A connection whose reader can stop: what is written, and what waits. */
class FakeConnection : public QIODevice {
  Q_OBJECT

 public:
  FakeConnection() { open(QIODevice::ReadWrite); }

  qint64 bytesToWrite() const override {
    return stopped ? LogStream::kBacklog + 1 : 0;
  }

  bool stopped = false;
  QByteArray written;

 protected:
  qint64 readData(char* /*data*/, qint64 /*most*/) override { return 0; }
  qint64 writeData(const char* data, qint64 size) override {
    written.append(data, static_cast<qsizetype>(size));
    return size;
  }
};

void add(qlog::Ring& ring, const QString& text) {
  ring.add(qlog::Record{.level = owl::log::Level::kInfo,
                        .message = text,
                        .category = QStringLiteral("owl.test"),
                        .where = {},
                        .time = QDateTime::currentDateTime()});
}

}  // namespace

class TestLogStream : public QObject {
  Q_OBJECT

 private slots:
  void theKeptLinesThenTheNewOnes() {
    qlog::Ring ring(10);
    owl::core::applog::RingFeed feed(ring);
    add(ring, QStringLiteral("before"));
    FakeConnection out;
    const LogStream stream(&out, 0, feed);
    QVERIFY(out.written.endsWith("[INFO] owl.test: before\n"));
    add(ring, QStringLiteral("after"));
    QTRY_VERIFY(out.written.endsWith("[INFO] owl.test: after\n"));
    QCOMPARE(out.written.count('\n'), 2);
  }

  void sinceSkipsTheLinesSeen() {
    qlog::Ring ring(10);
    owl::core::applog::RingFeed feed(ring);
    add(ring, QStringLiteral("one"));
    add(ring, QStringLiteral("two"));
    FakeConnection out;
    const LogStream stream(&out, 1, feed);
    QCOMPARE(out.written.count('\n'), 1);
    QVERIFY(out.written.endsWith("two\n"));
  }

  // A number of another run: only what comes next, never nothing for good.
  void aSincePastTheLastWaitsForTheNext() {
    qlog::Ring ring(10);
    owl::core::applog::RingFeed feed(ring);
    add(ring, QStringLiteral("old"));
    FakeConnection out;
    const LogStream stream(&out, 5000, feed);
    QVERIFY(out.written.isEmpty());
    add(ring, QStringLiteral("new"));
    QTRY_VERIFY(out.written.endsWith("new\n"));
  }

  void aStoppedReaderHoldsTheLinesBack() {
    qlog::Ring ring(3);
    owl::core::applog::RingFeed feed(ring);
    FakeConnection out;
    const LogStream stream(&out, 0, feed);
    out.stopped = true;
    for (int i = 1; i <= 5; ++i) add(ring, QStringLiteral("line %1").arg(i));
    QTest::qWait(LogStream::kGatherMs * 3);
    QVERIFY(out.written.isEmpty());
    out.stopped = false;
    emit out.bytesWritten(1);
    // The ring kept three of the five.
    QVERIFY2(out.written.startsWith("(2 lines gone"), out.written.constData());
    QCOMPARE(out.written.count('\n'), 4);
    QVERIFY(out.written.endsWith("line 5\n"));
  }

  // The connection gone: a line that comes then reaches nobody.
  void itGoesWithTheConnection() {
    qlog::Ring ring(10);
    owl::core::applog::RingFeed feed(ring);
    auto out = std::make_unique<FakeConnection>();
    new LogStream(out.get(), 0, feed);  // Its child: it goes with it.
    add(ring, QStringLiteral("queued"));
    out.reset();
    add(ring, QStringLiteral("nobody"));
    QTest::qWait(LogStream::kGatherMs * 2);
  }
};

QTEST_GUILESS_MAIN(TestLogStream)
#include "tst_logstream.moc"

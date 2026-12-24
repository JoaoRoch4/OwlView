// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QElapsedTimer>
#include <QTest>
#include <QUrl>
#include <atomic>
#include <chrono>
#include <future>
#include <memory>

#include "httpstub.h"
#include "streamfetch.h"

using owl::connection::web::StreamDevice;
using owl::connection::web::StreamFetch;

namespace {

constexpr int kTimeoutMs = 15000;

// Bytes that differ along their length: one in the wrong place shows.
QByteArray sample(qsizetype size) {
  QByteArray bytes(size, Qt::Uninitialized);
  for (qsizetype i = 0; i < size; ++i) {
    bytes[i] = static_cast<char>((i / 251 + i) % 253);
  }
  return bytes;
}

StreamFetch::Options quick() {
  return {.retry = std::chrono::milliseconds(20), .tries = 3, .spare = 0};
}

// FFmpeg's side, on a thread of its own, the server answering on the test's.
std::future<QByteArray> read(StreamDevice& device, qint64 at, qint64 length) {
  return std::async(std::launch::async, [&device, at, length] {
    if (!device.isOpen() && !device.open(QIODevice::ReadOnly)) {
      return QByteArray("not open");
    }
    device.seek(at);
    QByteArray all;
    while (all.size() < length) {
      const QByteArray some = device.read(length - all.size());
      if (some.isEmpty()) break;
      all += some;
    }
    return all;
  });
}

template <typename T>
bool done(const std::future<T>& future) {
  return future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

}  // namespace

// A video from the web, brought whole to a file while it is read.
class TestStreamFetch : public QObject {
  Q_OBJECT

 private slots:
  void bringsItWhole() {
    const QByteArray video = sample(300 * 1024);
    HttpStub server;
    server.serve(QStringLiteral("/a.mp4"), video);
    const auto fetch = std::make_shared<StreamFetch>(
        server.url(QStringLiteral("/a.mp4")), quick());
    StreamDevice device(fetch);
    auto all = read(device, 0, video.size());
    QTRY_VERIFY_WITH_TIMEOUT(done(all), kTimeoutMs);
    QCOMPARE(all.get(), video);
    QCOMPARE(device.size(), video.size());
    QVERIFY(device.atEnd());
    QTRY_VERIFY(fetch->look(0).whole);
    QCOMPARE(fetch->look(0).ahead_to, video.size());
  }

  // Nobody reads any more (paused): it goes on to the end all the same.
  void goesOnWithoutAReader() {
    HttpStub server;
    server.serve(QStringLiteral("/a.mp4"), sample(200 * 1024), {.chunk_ms = 5});
    const StreamFetch fetch(server.url(QStringLiteral("/a.mp4")), quick());
    QTRY_VERIFY_WITH_TIMEOUT(fetch.look(0).ahead_to > 0, kTimeoutMs);
    QTRY_VERIFY_WITH_TIMEOUT(fetch.look(0).whole, kTimeoutMs);
  }

  // A seek past what came: it is asked for at once, and what was skipped
  // comes after.
  void aSeekJumpsAhead() {
    const QByteArray video = sample(8 * 1024 * 1024);
    HttpStub server;
    server.serve(QStringLiteral("/a.mp4"), video, {.chunk_ms = 2});
    const auto fetch = std::make_shared<StreamFetch>(
        server.url(QStringLiteral("/a.mp4")), quick());
    StreamDevice device(fetch);
    auto start = read(device, 0, 1000);
    QTRY_VERIFY_WITH_TIMEOUT(done(start), kTimeoutMs);
    const qint64 far = 7 * 1024 * 1024;
    auto piece = read(device, far, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(done(piece), kTimeoutMs);
    QCOMPARE(piece.get(), video.mid(far, 5000));
    // Long before the bytes between would have come.
    QVERIFY(fetch->look(0).ahead_to < far);
    QCOMPARE(server.requests().last().value("range"),
             "bytes=" + QByteArray::number(far) + '-' +
                 QByteArray::number(video.size() - 1));
    QTRY_VERIFY_WITH_TIMEOUT(fetch->look(0).whole, kTimeoutMs);
    auto all = read(device, 0, video.size());
    QTRY_VERIFY_WITH_TIMEOUT(done(all), kTimeoutMs);
    QCOMPARE(all.get(), video);
  }

  // The connection drops now and then: it asks for the rest.
  void goesOnAfterADrop() {
    const QByteArray video = sample(100 * 1024);
    HttpStub server;
    server.serve(QStringLiteral("/a.mp4"), video, {.cut_after = 30'000});
    const auto fetch = std::make_shared<StreamFetch>(
        server.url(QStringLiteral("/a.mp4")), quick());
    StreamDevice device(fetch);
    auto all = read(device, 0, video.size());
    QTRY_VERIFY_WITH_TIMEOUT(done(all), kTimeoutMs);
    QCOMPARE(all.get(), video);
    QVERIFY(server.requests().size() >= 4);
  }

  // The link expired midway: the reads end with an error, not a wait.
  void givesUpWhenTheLinkIsGone() {
    const QByteArray video = sample(100 * 1024);
    HttpStub server;
    server.serve(QStringLiteral("/a.mp4"), video, {.cut_after = 30'000});
    const auto fetch = std::make_shared<StreamFetch>(
        server.url(QStringLiteral("/a.mp4")),
        StreamFetch::Options{
            .retry = std::chrono::milliseconds(300), .tries = 3, .spare = 0});
    StreamDevice device(fetch);
    QTRY_VERIFY_WITH_TIMEOUT(fetch->look(0).ahead_to > 0, kTimeoutMs);
    server.serve(QStringLiteral("/a.mp4"), video, {.status = 403});
    auto all = read(device, 0, video.size());
    QTRY_VERIFY_WITH_TIMEOUT(done(all), kTimeoutMs);
    QVERIFY(all.get().size() < video.size());
    QVERIFY(fetch->look(0).failed);
    QVERIFY(!fetch->look(0).refused);
  }

  void whatCantBeBrought_data() {
    QTest::addColumn<bool>("ranges");
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("type");
    QTest::newRow("no Range") << false << 200 << QByteArray("video/mp4");
    QTest::newRow("gone") << true << 404 << QByteArray();
    QTest::newRow("HLS") << true << 200
                         << QByteArray("application/vnd.apple.mpegURL");
    QTest::newRow("a page") << true << 200 << QByteArray("text/html");
  }

  // Said before anything is read: the player gets the link itself.
  void whatCantBeBrought() {
    QFETCH(bool, ranges);
    QFETCH(int, status);
    QFETCH(QByteArray, type);
    HttpStub server;
    server.serve(QStringLiteral("/a"), sample(50 * 1024),
                 {.ranges = ranges, .status = status, .type = type});
    const auto fetch = std::make_shared<StreamFetch>(
        server.url(QStringLiteral("/a")), quick());
    StreamDevice device(fetch);
    auto all = read(device, 0, 10);
    QTRY_VERIFY_WITH_TIMEOUT(done(all), kTimeoutMs);
    QCOMPARE(all.get(), QByteArray("not open"));
    QVERIFY(fetch->look(0).refused);
  }

  // The player waits for its reads before it takes another video: one kept
  // waiting ends at once, and so does an open().
  void hangingUpEndsTheWaits() {
    HttpStub server;
    server.serve(QStringLiteral("/a.mp4"), sample(4 * 1024 * 1024),
                 {.chunk_ms = 200});
    const auto fetch = std::make_shared<StreamFetch>(
        server.url(QStringLiteral("/a.mp4")), quick());
    StreamDevice device(fetch);
    auto all = read(device, 0, 4 * 1024 * 1024);
    QTest::qWait(300);
    QVERIFY(!done(all));
    QElapsedTimer clock;
    clock.start();
    device.hangUp();
    QTRY_VERIFY(done(all));
    QVERIFY(clock.elapsed() < 1000);
    // Its bytes stay for another reader (the player back from its rest).
    StreamDevice again(fetch);
    auto start = read(again, 0, 1000);
    QTRY_VERIFY_WITH_TIMEOUT(done(start), kTimeoutMs);
    QCOMPARE(start.get().size(), 1000);
  }

  void saysHowFastItComes() {
    HttpStub server;
    server.serve(QStringLiteral("/a.mp4"), sample(1024 * 1024),
                 {.chunk_ms = 20});  // 8 KiB each 20 ms: about 400 KB/s.
    const StreamFetch fetch(server.url(QStringLiteral("/a.mp4")), quick());
    QTRY_VERIFY_WITH_TIMEOUT(fetch.look(0).speed > 0, kTimeoutMs);
    const double speed = fetch.look(0).speed;
    QVERIFY2(speed > 40'000 && speed < 900'000,
             qPrintable(QString::number(speed)));
  }
};

QTEST_GUILESS_MAIN(TestStreamFetch)
#include "tst_streamfetch.moc"

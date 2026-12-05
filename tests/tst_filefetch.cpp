// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QFile>
#include <QList>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <chrono>
#include <future>
#include <memory>
#include <utility>

#include "filefetch.h"
#include "httpstub.h"

namespace {

// 200 KiB that differ along their length: a piece put back in the wrong
// place shows.
QByteArray sample() {
  QByteArray bytes(200 * 1024, Qt::Uninitialized);
  for (qsizetype i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<char>(i % 251);
  }
  return bytes;
}

QByteArray contents(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void write(const QString& path, const QByteArray& bytes) {
  QFile file(path);
  if (file.open(QIODevice::WriteOnly)) file.write(bytes);
}

// fetch() on a thread of its own, the server answering on the test's.
struct Run {
  std::future<owl::connection::web::filefetch::Result> future;
  bool done() const {
    return future.wait_for(std::chrono::seconds(0)) ==
           std::future_status::ready;
  }
};

Run start(const QUrl& url, const QString& part, const QUrl& referer = {},
          owl::connection::web::filefetch::ProgressHandler progress = {}) {
  return {std::async(std::launch::async, [url, part, referer,
                                          progress = std::move(progress)] {
    return owl::connection::web::filefetch::fetch(url, part, referer, progress);
  })};
}

constexpr int kTimeoutMs = 15000;

}  // namespace

// The Downloads tab's pictures, fetched by libcurl into a part file that a
// pause leaves for later.
class TestFileFetch : public QObject {
  Q_OBJECT

 private slots:
  void fetchesAFile() {
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), sample());
    QTemporaryDir dir;
    const QString part = dir.filePath(QStringLiteral("a.jpg.part"));
    Run run = start(server.url(QStringLiteral("/a.jpg")), part);
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), kTimeoutMs);
    const owl::connection::web::filefetch::Result result = run.future.get();
    QCOMPARE(result.error, QString());
    QVERIFY(!result.stopped);
    QCOMPARE(contents(part), sample());
  }

  // A part already there: only the rest is asked for.
  void resumesWithRange() {
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), sample());
    QTemporaryDir dir;
    const QString part = dir.filePath(QStringLiteral("a.jpg.part"));
    write(part, sample().left(1000));
    Run run = start(server.url(QStringLiteral("/a.jpg")), part);
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), kTimeoutMs);
    QCOMPARE(run.future.get().error, QString());
    QCOMPARE(server.requests().value(0).value("range"),
             QByteArray("bytes=1000-"));
    QCOMPARE(contents(part), sample());
  }

  // A server that sends the whole file again: the part starts over, not
  // the file twice.
  void startsOverWhenRangeIsIgnored() {
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), sample(), {.ranges = false});
    QTemporaryDir dir;
    const QString part = dir.filePath(QStringLiteral("a.jpg.part"));
    write(part, QByteArray(1000, 'x'));
    Run run = start(server.url(QStringLiteral("/a.jpg")), part);
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), kTimeoutMs);
    QCOMPARE(run.future.get().error, QString());
    QCOMPARE(contents(part), sample());
  }

  // Paused: the transfer ends at once, its part kept for the resume.
  void stopsWhenAsked() {
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), sample(), {.chunk_ms = 50});
    QTemporaryDir dir;
    const QString part = dir.filePath(QStringLiteral("a.jpg.part"));
    Run run = start(
        server.url(QStringLiteral("/a.jpg")), part, {},
        [](const owl::connection::web::filefetch::Progress&) { return false; });
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), kTimeoutMs);
    const owl::connection::web::filefetch::Result result = run.future.get();
    QVERIFY(result.stopped);
    QCOMPARE(result.error, QString());
    QVERIFY(QFile::exists(part));
    QVERIFY(contents(part).size() < sample().size());
  }

  void failsOn404() {
    HttpStub server;
    QTemporaryDir dir;
    Run run = start(server.url(QStringLiteral("/gone.jpg")),
                    dir.filePath(QStringLiteral("gone.jpg.part")));
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), kTimeoutMs);
    const owl::connection::web::filefetch::Result result = run.future.get();
    QVERIFY(!result.error.isEmpty());
    QVERIFY(!result.stopped);
    QCOMPARE(server.requests().size(), 1);
  }

  // The site, which some file hosts want (rule34's fast one).
  void sendsTheReferer() {
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), sample());
    QTemporaryDir dir;
    Run run = start(server.url(QStringLiteral("/a.jpg")),
                    dir.filePath(QStringLiteral("a.jpg.part")),
                    QUrl(QStringLiteral("https://site.test/")));
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), kTimeoutMs);
    QCOMPARE(run.future.get().error, QString());
    QCOMPARE(server.requests().value(0).value("referer"),
             QByteArray("https://site.test/"));
  }

  // No length from the server: no total to show, and it still completes.
  void aFileOfUnknownSizeCompletes() {
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), sample(), {.length = false});
    QTemporaryDir dir;
    const QString part = dir.filePath(QStringLiteral("a.jpg.part"));
    // Read once the run is over (future.get() orders it after the writes).
    auto totals = std::make_shared<QList<qint64>>();
    Run run = start(
        server.url(QStringLiteral("/a.jpg")), part, {},
        [totals](const owl::connection::web::filefetch::Progress& progress) {
          totals->append(progress.total);
          return true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), kTimeoutMs);
    QCOMPARE(run.future.get().error, QString());
    QCOMPARE(contents(part), sample());
    QVERIFY(!totals->isEmpty());
    for (const qint64 total : std::as_const(*totals)) QCOMPARE(total, -1);
  }
};

QTEST_GUILESS_MAIN(TestFileFetch)
#include "tst_filefetch.moc"

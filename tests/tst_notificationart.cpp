// SPDX-License-Identifier: BSD-3-Clause
// The media notification's picture (NotificationArt): made off the asking
// thread, two at a time, and only the last one asked is kept.

#include <QByteArray>
#include <QObject>
#include <QScopeGuard>
#include <QSemaphore>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QThread>
#include <QUrl>
#include <atomic>

#include "notificationart.h"

using owl::media::thumbs::NotificationArt;

namespace {

QUrl url(const QString& key) { return QUrl(QStringLiteral("file:///") + key); }

const QString kA = QStringLiteral("a");
const QString kB = QStringLiteral("b");
const QString kC = QStringLiteral("c");

}  // namespace

class TestNotificationArt : public QObject {
  Q_OBJECT

 private slots:
  // The stall of 2026-12-22: the picture was made while the GUI waited.
  void asksWithoutWaiting() {
    QSemaphore go;
    std::atomic<QThread*> maker = nullptr;
    NotificationArt art([&](const QString& key) {
      maker = QThread::currentThread();
      go.acquire();
      return key.toUtf8();
    });
    QSignalSpy made(&art, &NotificationArt::made);
    QVERIFY(art.bytes(url(kA), kA).isEmpty());  // Back, still not made.
    QTRY_VERIFY(maker.load() != nullptr);
    QVERIFY(maker.load() != QThread::currentThread());
    QVERIFY(art.bytes(url(kA), kA).isEmpty());  // On its way: not twice.
    go.release();
    QTRY_COMPARE(made.count(), 1);
    QCOMPARE(made.first().first().toUrl(), url(kA));
    QCOMPARE(art.bytes(url(kA), kA), QByteArray("a"));
    QCOMPARE(go.available(), 0);
  }

  // A video skipped at once: the next one's picture doesn't wait for its,
  // and what comes late is dropped.
  void theNextDoesNotWaitForTheLast() {
    QSemaphore slow;
    std::atomic<int> begun = 0;
    NotificationArt art([&](const QString& key) {
      ++begun;
      if (key == kA) slow.acquire();
      return key.toUtf8();
    });
    QSignalSpy made(&art, &NotificationArt::made);
    art.bytes(url(kA), kA);
    QTRY_COMPARE(begun.load(), 1);
    art.bytes(url(kB), kB);
    QTRY_COMPARE(made.count(), 1);
    QCOMPARE(art.bytes(url(kB), kB), QByteArray("b"));
    slow.release();
    QTest::qWait(100);
    QCOMPARE(made.count(), 1);
    QCOMPARE(art.bytes(url(kB), kB), QByteArray("b"));
  }

  // Both threads taken: one that nobody wants any more is never made.
  void theOnesSkippedAreNotMade() {
    QSemaphore slow;
    std::atomic<int> begun = 0;
    std::atomic<bool> c_made = false;
    NotificationArt art([&](const QString& key) {
      ++begun;
      if (key == kC) c_made = true;
      if (key == kA || key == kB) slow.acquire();
      return key.toUtf8();
    });
    // A check that fails leaves here with both still held: ~NotificationArt
    // would wait for them until the test's timeout.
    const auto let_go = qScopeGuard([&slow] { slow.release(2); });
    QSignalSpy made(&art, &NotificationArt::made);
    art.bytes(url(kA), kA);
    QTRY_COMPARE(begun.load(), 1);  // Skipped too, if b came before it began.
    art.bytes(url(kB), kB);
    QTRY_COMPARE(begun.load(), 2);
    art.bytes(url(kC), kC);
    const QString last = QStringLiteral("d");
    art.bytes(url(last), last);
    slow.release(2);
    QTRY_COMPARE(made.count(), 1);
    QCOMPARE(art.bytes(url(last), last), QByteArray("d"));
    QVERIFY(!c_made.load());
  }

  // Its page isn't written yet: nothing is told, and it is asked again.
  void noneYetIsAskedAgain() {
    std::atomic<int> calls = 0;
    NotificationArt art([&](const QString& /*key*/) {
      return ++calls == 1 ? QByteArray() : QByteArray("later");
    });
    QSignalSpy made(&art, &NotificationArt::made);
    QVERIFY(art.bytes(url(kA), kA).isEmpty());
    QTRY_COMPARE(calls.load(), 1);
    QTest::qWait(50);
    QCOMPARE(made.count(), 0);
    QTRY_VERIFY(!art.bytes(url(kA), kA).isEmpty());
    QCOMPARE(art.bytes(url(kA), kA), QByteArray("later"));
    QCOMPARE(made.count(), 1);
  }

  // A better page came while the old one was being read: the old picture
  // isn't kept in its place.
  void forgottenWhileMade() {
    QSemaphore go;
    std::atomic<int> calls = 0;
    NotificationArt art([&](const QString& /*key*/) {
      if (++calls > 1) return QByteArray("new");
      go.acquire();
      return QByteArray("old");
    });
    QSignalSpy made(&art, &NotificationArt::made);
    art.bytes(url(kA), kA);
    QTRY_COMPARE(calls.load(), 1);
    art.forget(kA);
    art.bytes(url(kA), kA);
    QTRY_COMPARE(made.count(), 1);
    go.release();
    QTest::qWait(50);
    QCOMPARE(art.bytes(url(kA), kA), QByteArray("new"));
    art.forget(kA);
    QVERIFY(art.bytes(url(kA), kA).isEmpty());
    QTRY_COMPARE(made.count(), 2);
  }

  // Destroyed with one under way: it waits, and tells nothing.
  void destroyedWhileMaking() {
    std::atomic<bool> done = false;
    QSemaphore begun;
    {
      NotificationArt art([&](const QString& key) {
        begun.release();
        QThread::msleep(100);
        done = true;
        return key.toUtf8();
      });
      art.bytes(url(kA), kA);
      begun.acquire();
    }
    QVERIFY(done.load());
  }
};

QTEST_GUILESS_MAIN(TestNotificationArt)
#include "tst_notificationart.moc"

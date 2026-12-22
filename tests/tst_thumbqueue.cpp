// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QStringList>
#include <QTest>

#include "thumbqueue.h"

namespace {

// Everything left, in the order the decoding thread takes it.
QStringList drain(owl::media::thumbs::ThumbQueue& queue) {
  QStringList keys;
  while (!queue.empty()) keys.append(queue.take());
  return keys;
}

}  // namespace

// The decoding thread's order (the user's request of 2026-11-18: the frames
// on screen with no picture go first, not the ones a list keeps ready
// below the screen).
class TestThumbQueue : public QObject {
  Q_OBJECT

 private slots:
  // A list asks top to bottom, the frames below the screen last: made in
  // that order, the top first (newest first made the farthest first).
  void requestsGoInTheOrderTheyCame() {
    owl::media::thumbs::ThumbQueue queue;
    for (const char* key : {"a", "b", "c", "d"}) {
      queue.add(QString::fromLatin1(key));
    }
    QCOMPARE(drain(queue), QStringList({"a", "b", "c", "d"}));
  }

  // A frame on screen goes ahead of every frame waiting off it.
  void aRaisedKeyGoesFirst() {
    owl::media::thumbs::ThumbQueue queue;
    queue.add(QStringLiteral("a"));
    queue.add(QStringLiteral("b"));
    queue.add(QStringLiteral("c"));
    queue.raise(QStringLiteral("c"));
    QCOMPARE(drain(queue), QStringList({"c", "a", "b"}));
  }

  // A list's frames come on screen top to bottom: raised ones go in that
  // order, all ahead of the rest (newest first made the bottom one first).
  void raisesGoInTheOrderTheyCame() {
    owl::media::thumbs::ThumbQueue queue;
    for (const char* key : {"a", "b", "c", "d", "e"}) {
      queue.add(QString::fromLatin1(key));
    }
    queue.raise(QStringLiteral("b"));
    queue.raise(QStringLiteral("d"));
    queue.raise(QStringLiteral("c"));
    queue.raise(QStringLiteral("b"));  // Raised already: keeps its place.
    QCOMPARE(drain(queue), QStringList({"b", "d", "c", "a", "e"}));
  }

  // Requests that reach the service bottom first (QML's reader thread takes
  // its newest job first) are made top first once their frames are raised.
  void raisesOrderABackwardsBurst() {
    owl::media::thumbs::ThumbQueue queue;
    for (const char* key : {"d", "c", "b", "a"}) {
      queue.add(QString::fromLatin1(key));
    }
    for (const char* key : {"a", "b", "c", "d"}) {
      queue.raise(QString::fromLatin1(key));
    }
    QCOMPARE(drain(queue), QStringList({"a", "b", "c", "d"}));
  }

  // A frame scrolled off screen (still in the list's buffer) goes back
  // behind the ones on screen, as an ordinary request.
  void aLoweredKeyGoesBehindTheRaised() {
    owl::media::thumbs::ThumbQueue queue;
    for (const char* key : {"a", "b", "c"}) {
      queue.add(QString::fromLatin1(key));
    }
    queue.raise(QStringLiteral("a"));
    queue.raise(QStringLiteral("b"));
    queue.lower(QStringLiteral("a"));
    QCOMPARE(drain(queue), QStringList({"b", "a", "c"}));
  }

  // Lowered before its request came: the early raise is forgotten.
  void aLowerForgetsAnEarlyRaise() {
    owl::media::thumbs::ThumbQueue queue;
    queue.add(QStringLiteral("a"));
    queue.raise(QStringLiteral("b"));
    queue.lower(QStringLiteral("b"));
    queue.add(QStringLiteral("b"));
    QCOMPARE(drain(queue), QStringList({"a", "b"}));
  }

  // QML's reader thread hands the request over after the frame said it is
  // on screen: the raise waits for it.
  void aRaiseBeforeItsRequestCounts() {
    owl::media::thumbs::ThumbQueue queue;
    queue.add(QStringLiteral("a"));
    queue.raise(QStringLiteral("c"));
    queue.raise(QStringLiteral("b"));
    QCOMPARE(queue.size(), 1);  // Nothing to make for b or c yet.
    queue.add(QStringLiteral("b"));
    queue.add(QStringLiteral("c"));
    // In the order they were raised, not the order their requests came.
    QCOMPARE(drain(queue), QStringList({"c", "b", "a"}));
    // Used once: a later request for b is an ordinary one.
    queue.add(QStringLiteral("a"));
    queue.add(QStringLiteral("b"));
    QCOMPARE(drain(queue), QStringList({"a", "b"}));
  }

  // What the phone does (2026-11-18, the thumbnails still bottom up): a
  // list makes its frames top to bottom, and each raises itself at once,
  // before QML's reader thread hands the requests over, newest first. The
  // raises' order wins.
  void earlyRaisesKeepTheirOrderOverABackwardsBurst() {
    owl::media::thumbs::ThumbQueue queue;
    for (const char* key : {"a", "b", "c", "d"}) {
      queue.raise(QString::fromLatin1(key));
    }
    for (const char* key : {"e", "d", "c", "b", "a"}) {
      queue.add(QString::fromLatin1(key));
    }
    QCOMPARE(drain(queue), QStringList({"a", "b", "c", "d", "e"}));
  }

  // Raised early, one of them lowered (it left the screen) before its
  // request came: the others keep their order.
  void anEarlyRaiseLoweredLeavesTheOthers() {
    owl::media::thumbs::ThumbQueue queue;
    for (const char* key : {"a", "b", "c"}) {
      queue.raise(QString::fromLatin1(key));
    }
    queue.lower(QStringLiteral("b"));
    for (const char* key : {"c", "b", "a"}) {
      queue.add(QString::fromLatin1(key));
    }
    QCOMPARE(drain(queue), QStringList({"a", "c", "b"}));
  }

  // A second request for a key keeps its place.
  void aKeyIsQueuedOnce() {
    owl::media::thumbs::ThumbQueue queue;
    queue.add(QStringLiteral("a"));
    queue.add(QStringLiteral("b"));
    queue.add(QStringLiteral("a"));
    QCOMPARE(drain(queue), QStringList({"a", "b"}));
  }

  // Scrolled away before its turn (QQuickImageResponse::cancel).
  void aRemovedKeyIsNotMade() {
    owl::media::thumbs::ThumbQueue queue;
    queue.add(QStringLiteral("a"));
    queue.add(QStringLiteral("b"));
    queue.raise(QStringLiteral("b"));
    queue.remove(QStringLiteral("b"));
    QCOMPARE(drain(queue), QStringList({"a"}));
    QCOMPARE(queue.take(), QString());
  }

  // Raises whose request never comes (the page was on the disk: a reader
  // thread served it) don't pile up: only the newest are kept.
  void earlyRaisesAreBounded() {
    owl::media::thumbs::ThumbQueue queue;
    queue.raise(QStringLiteral("old"));
    for (int i = 0; i < owl::media::thumbs::ThumbQueue::kMaxEarly; ++i) {
      queue.raise(QString::number(i));
    }
    queue.add(QStringLiteral("x"));
    queue.add(QStringLiteral("old"));
    queue.add(QString::number(owl::media::thumbs::ThumbQueue::kMaxEarly - 1));
    QCOMPARE(drain(queue),
             QStringList({QString::number(
                              owl::media::thumbs::ThumbQueue::kMaxEarly - 1),
                          QStringLiteral("x"), QStringLiteral("old")}));
  }

  // The second decoding thread makes only what needs no decoder: it takes
  // the first such key in the queue's order, raised ones first, and leaves
  // the others in their places.
  void takeIfTakesTheFirstThatFits() {
    owl::media::thumbs::ThumbQueue queue;
    for (const char* key : {"v1", "i1", "v2", "i2"}) {
      queue.add(QString::fromLatin1(key));
    }
    queue.raise(QStringLiteral("i2"));
    const auto image = [](const QString& key) {
      return key.startsWith(QLatin1Char('i'));
    };
    QCOMPARE(queue.takeIf(image), QStringLiteral("i2"));
    QCOMPARE(queue.raisedCount(), 0);
    QCOMPARE(queue.takeIf(image), QStringLiteral("i1"));
    QCOMPARE(queue.takeIf(image), QString());
    QCOMPARE(drain(queue), QStringList({"v1", "v2"}));
  }

  // One taken from among the raised ones keeps the others raised, ahead of
  // the rest.
  void takeIfKeepsTheOtherRaised() {
    owl::media::thumbs::ThumbQueue queue;
    for (const char* key : {"a", "b", "c", "d"}) {
      queue.add(QString::fromLatin1(key));
    }
    queue.raise(QStringLiteral("c"));
    queue.raise(QStringLiteral("d"));
    QCOMPARE(queue.takeIf(
                 [](const QString& key) { return key == QStringLiteral("d"); }),
             QStringLiteral("d"));
    QCOMPARE(queue.raisedCount(), 1);
    QCOMPARE(drain(queue), QStringList({"c", "a", "b"}));
  }

  // A video waits for the one thread with the decoder; the others leave it
  // (kAhead took it for work it had, and the app fell, 2026-12-22).
  void onlyOneLaneTakesVideos() {
    using owl::media::thumbs::Lane;
    using owl::media::thumbs::laneTakes;
    QVERIFY(laneTakes(Lane::kAll, true));
    QVERIFY(!laneTakes(Lane::kNoDecoder, true));
    QVERIFY(!laneTakes(Lane::kAhead, true));
    for (const Lane lane : {Lane::kAll, Lane::kNoDecoder, Lane::kAhead}) {
      QVERIFY(laneTakes(lane, false));
    }
  }
};

QTEST_MAIN(TestThumbQueue)
#include "tst_thumbqueue.moc"

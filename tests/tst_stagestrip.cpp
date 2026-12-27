// SPDX-License-Identifier: BSD-3-Clause
// The player's strip: pictures and videos glued to each other, scrolled (the
// user, 2026-12-24: "uma grudada na outra. Não é uma só indo para a tela").

#include <QImage>
#include <QList>
#include <QRectF>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "playlistmodel.h"
#include "stagestrip.h"

using owl::library::playlist::PlaylistModel;
using owl::media::playback::StageStrip;

namespace {

/** A phone upright over nine files; no shapes known, so videos are 16:9. */
struct Phone {
  PlaylistModel queue;
  StageStrip strip;

  explicit Phone(int current = 4, const char* ending = ".mp4") {
    queue.clear();
    QList<QUrl> files;
    for (int n = 0; n < 9; ++n) {
      files.append(QUrl::fromLocalFile(QStringLiteral("/m/%1").arg(n) +
                                       QLatin1String(ending)));
    }
    queue.append(files);
    queue.setCurrentIndex(current);
    strip.setWidth(360);
    strip.setHeight(800);
    strip.setQueue(&queue);
    strip.setEnabled(true);
    // The player plays what is chosen.
    QObject::connect(&strip, &StageStrip::chosen, &queue,
                     &PlaylistModel::setCurrentIndex);
  }

  /** The row at each place, top to bottom or left to right. */
  QList<int> rows() const {
    QList<int> found;
    for (int at = 0; at < strip.rowCount(); ++at) {
      found.append(strip.data(strip.index(at), StageStrip::kRowRole).toInt());
    }
    return found;
  }
  QRectF place(int row) const {
    const auto at = static_cast<int>(rows().indexOf(row));
    return at < 0
               ? QRectF()
               : strip.data(strip.index(at), StageStrip::kPlaceRole).toRectF();
  }
  /** Until it stops by itself. */
  bool runOut() const {
    return QTest::qWaitFor([this] { return !strip.settling(); }, 10000);
  }
  /** Where row's start is on the screen. */
  qreal onScreen(int row) const {
    return strip.vertical() ? place(row).top() + strip.stripY()
                            : place(row).left() + strip.stripX();
  }
};

constexpr qreal kVideo = 360.0 * 9 / 16;  // 202.5

}  // namespace

class TestStageStrip : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // At rest the one on show is in the middle, and its neighbours touch it.
  void gluedToEachOther() {
    const Phone phone;
    QCOMPARE(phone.strip.stripY(), 0.0);
    const QRectF shown = phone.place(4);
    QCOMPARE(shown, QRectF(0, (800 - kVideo) / 2, 360, kVideo));
    const QList<int> rows = phone.rows();
    QVERIFY(rows.contains(2) && rows.contains(6));
    for (qsizetype at = 1; at < rows.size(); ++at) {
      QCOMPARE(rows.at(at), rows.at(at - 1) + 1);
      QCOMPARE(phone.place(rows.at(at)).top(),
               phone.place(rows.at(at - 1)).bottom());
    }
  }

  // It goes with the finger and stays where it is let go: between two, both
  // on screen; the one in the middle plays, and nothing jumps.
  void itStopsAnywhere() {
    Phone phone;
    const QSignalSpy chosen(&phone.strip, &StageStrip::chosen);
    QVERIFY(!phone.strip.drag(0, -8, 10));  // A tap may be.
    QVERIFY(phone.strip.drag(0, -114, 400));
    QCOMPARE(phone.strip.stripY(), -100.0);
    QVERIFY(phone.strip.drag(0, -144, 800));
    const qreal fifth = phone.place(5).top() + phone.strip.stripY();
    phone.strip.release(1500);  // Held still: no fling.
    QCOMPARE(chosen.count(), 1);
    QCOMPARE(chosen.at(0).at(0).toInt(), 5);
    QCOMPARE(phone.queue.currentIndex(), 5);
    QVERIFY(!phone.strip.settling());
    // Counted from the fifth now, in the same place on the screen.
    QCOMPARE(phone.place(5).top() + phone.strip.stripY(), fifth);
    QVERIFY(phone.strip.stripY() > 0);
  }

  // Thrown, it runs on past many, as a list does.
  void aFlingRunsOn() {
    Phone phone(0);
    const QSignalSpy chosen(&phone.strip, &StageStrip::chosen);
    for (int step = 1; step <= 6; ++step) {
      phone.strip.drag(0, -14 - 25 * step, 16 * step);
    }
    phone.strip.release(100);
    QVERIFY(phone.strip.settling());
    QVERIFY(phone.strip.goal() < -400);
    QVERIFY(phone.strip.settleMs() > 300);
    QCOMPARE(chosen.count(), 0);
    QVERIFY(phone.runOut());
    QCOMPARE(chosen.count(), 1);
    QVERIFY(chosen.at(0).at(0).toInt() >= 3);
    // Never past the last one in the middle.
    QVERIFY(phone.strip.along() <= 800);
  }

  // A finger on it stops it; lifted, the one there plays.
  void aFingerStopsIt() {
    Phone phone(0);
    const QSignalSpy chosen(&phone.strip, &StageStrip::chosen);
    phone.strip.drag(0, -64, 16);
    phone.strip.drag(0, -164, 32);
    phone.strip.release(40);
    QVERIFY(QTest::qWaitFor([&] { return phone.strip.along() < -420; }));
    phone.strip.halt();
    QVERIFY(!phone.strip.settling());
    const qreal there = phone.strip.along();
    QTest::qWait(50);
    QCOMPARE(phone.strip.along(), there);
    QCOMPARE(chosen.count(), 0);
    phone.strip.arrive();
    QCOMPARE(chosen.count(), 1);
    QVERIFY(chosen.at(0).at(0).toInt() >= 2);
  }

  // Stopped past an end (a finger caught it on its way back, or a second one
  // took the first's drag): it goes back all the same.
  void neverLeftPastAnEnd() {
    Phone phone(8);
    phone.strip.drag(0, -414, 500);
    phone.strip.release(1500);
    QVERIFY(phone.strip.settling());
    phone.strip.halt();
    QVERIFY(phone.strip.along() < -50);
    phone.strip.arrive();
    QVERIFY(phone.runOut());
    QCOMPARE(phone.strip.along(), 0.0);
    // Two fingers that zoom hold it where it is; not after them.
    phone.strip.drag(0, -414, 500);
    phone.strip.release(1500);
    phone.strip.setLocked(true);
    QVERIFY(!phone.strip.settling());
    phone.strip.setLocked(false);
    QVERIFY(phone.runOut());
    QCOMPARE(phone.strip.along(), 0.0);
    QCOMPARE(phone.queue.currentIndex(), 8);
  }

  // What shows stays put when what is above it turns out taller, or when the
  // frame gets shorter (a video's bar under it).
  void whatShowsStaysPut() {
    Phone phone(4, ".jpg");
    phone.strip.drag(0, -654, 900);  // The fifth in the middle, not chosen yet.
    const qreal fifth = phone.onScreen(5);
    phone.strip.setShownAspect(0.5);
    QCOMPARE(phone.onScreen(5), fifth);
    phone.strip.setHeight(640);
    QCOMPARE(phone.onScreen(5), fifth);
    phone.strip.release(2000);
    QCOMPARE(phone.queue.currentIndex(), 5);
    QCOMPARE(phone.onScreen(5), fifth);
  }

  // The player goes on to the next one under a finger: it isn't pulled away.
  void theNextOneUnderAFinger() {
    Phone phone;
    phone.strip.drag(0, -54, 400);
    const qreal fourth = phone.onScreen(4);
    phone.queue.setCurrentIndex(5);
    QCOMPARE(phone.onScreen(4), fourth);
    phone.strip.drag(0, -64, 500);
    QCOMPARE(phone.onScreen(4), fourth - 10);
  }

  void theEndsResist() {
    Phone phone(0);
    phone.strip.drag(0, 414, 500);
    QCOMPARE(phone.strip.along(), 400 * StageStrip::kResist);
    phone.strip.release(1500);
    QCOMPARE(phone.strip.goal(), 0.0);
    QVERIFY(phone.runOut());
    QCOMPARE(phone.queue.currentIndex(), 0);
    phone.queue.setCurrentIndex(8);
    phone.strip.drag(0, -414, 500);
    QCOMPARE(phone.strip.along(), -400 * StageStrip::kResist);
  }

  // Sideways too, side by side; a video's slow drag is the seek's.
  void sidewaysToo() {
    Phone phone(4, ".jpg");
    phone.strip.setVertical(false);
    QVERIFY(phone.strip.drag(-114, 5, 400));
    QCOMPARE(phone.strip.stripX(), -100.0);
    QCOMPARE(phone.strip.stripY(), 0.0);
    QCOMPARE(phone.place(5).left(), phone.place(4).right());
    QCOMPARE(phone.place(3).right(), phone.place(4).left());
    phone.strip.release(1500);
    phone.strip.setSeeks(true);
    QVERIFY(!phone.strip.drag(-200, 5, 400));
    // Its quick swipe goes to the next one, in the middle.
    QVERIFY(phone.strip.swiped(1));
    QVERIFY(phone.runOut());
    QCOMPARE(phone.queue.currentIndex(), 5);
    QCOMPARE(phone.strip.along(), 0.0);
  }

  // A finger never turns it: only the button does (the user, 2026-12-26:
  // "tinha que ter um toggle, não é mexendo o dedo").
  void aFingerNeverTurnsIt() {
    Phone phone(4, ".jpg");
    QVERIFY(!phone.strip.drag(-200, 5, 400));
    QVERIFY(phone.strip.swiped(1));  // Answered: it stays.
    QVERIFY(!phone.strip.settling());
    QVERIFY(phone.strip.drag(5, -114, 400));
    QVERIFY(phone.strip.drag(-200, -114, 500));  // Its own until it lifts.
    QCOMPARE(phone.strip.stripX(), 0.0);
    QCOMPARE(phone.strip.stripY(), -100.0);
    phone.strip.release(1500);
    // Turned, it starts from the one on show, in the middle.
    phone.strip.setVertical(false);
    QCOMPARE(phone.strip.along(), 0.0);
    QVERIFY(!phone.strip.drag(5, -200, 400));
    QVERIFY(phone.strip.drag(-114, 5, 400));
    phone.strip.release(1500);
    phone.strip.setEnabled(false);
    QVERIFY(!phone.strip.swiped(1));  // The player's, then.
  }

  // The next button, or the end of a video: the strip goes there.
  void thePlayersNextGlides() {
    Phone phone;
    phone.queue.setCurrentIndex(5);
    QVERIFY(phone.strip.settling());
    QCOMPARE(phone.strip.goal(), 0.0);
    QCOMPARE(phone.strip.along(), kVideo);  // Where it was, just below.
    QVERIFY(phone.runOut());
    QCOMPARE(phone.queue.currentIndex(), 5);
    // Far away: there at once.
    QList<QUrl> more;
    for (int n = 0; n < 40; ++n) {
      more.append(QUrl::fromLocalFile(QStringLiteral("/m/more%1.mp4").arg(n)));
    }
    phone.queue.append(more);
    phone.queue.setCurrentIndex(45);
    QVERIFY(!phone.strip.settling());
    QCOMPARE(phone.strip.along(), 0.0);
  }

  // A long picture is as wide as the frame, and is scrolled through.
  void aLongPictureIsScrolled() {
    Phone phone(4, ".jpg");
    phone.strip.setShownAspect(0.2);
    QCOMPARE(phone.place(4), QRectF(0, 0, 360, 1800));
    QCOMPARE(phone.place(5).top(), 1800.0);
    phone.strip.drag(0, -614, 900);
    phone.strip.release(2000);
    QCOMPARE(phone.strip.stripY(), -600.0);
    QCOMPARE(phone.queue.currentIndex(), 4);
  }

  // The ones that stay near keep their rows: their pictures aren't asked
  // again.
  void scrollingKeepsTheItems() {
    Phone phone;
    const QSignalSpy reset(&phone.strip, &QAbstractItemModel::modelReset);
    const QSignalSpy removed(&phone.strip, &QAbstractItemModel::rowsRemoved);
    phone.strip.drag(0, -50, 100);
    phone.strip.release(1500);
    QCOMPARE(reset.count(), 0);
    QCOMPARE(removed.count(), 0);
  }

  void offOrLockedTakesNoFinger() {
    Phone phone;
    phone.strip.setLocked(true);
    QVERIFY(!phone.strip.drag(0, -200, 100));
    phone.strip.setLocked(false);
    phone.strip.setEnabled(false);
    QCOMPARE(phone.strip.rowCount(), 0);
    QVERIFY(!phone.strip.drag(0, -200, 100));
    QVERIFY(!phone.strip.step(1));
  }
};

QTEST_MAIN(TestStageStrip)
#include "tst_stagestrip.moc"

// SPDX-License-Identifier: BSD-3-Clause
// The thumbnails made before a frame asks for them: which one comes next
// (AheadPlan), and whether it may be made now (aheadWait).

#include <QObject>
#include <QStringList>
#include <QTest>
#include <QUrl>
#include <chrono>
#include <optional>
#include <vector>

#include "aheadplan.h"

using owl::media::thumbs::AheadConditions;
using owl::media::thumbs::AheadPlan;
using owl::media::thumbs::aheadWait;
using namespace std::chrono_literals;

namespace {

QUrl url(const QString& name) {
  return QUrl(QStringLiteral("file:///") + name);
}

/** names' sources; the ones ending in ".mp4" are videos. */
std::vector<AheadPlan::Item> gallery(const QStringList& names) {
  std::vector<AheadPlan::Item> all;
  for (const QString& name : names) {
    all.push_back({url(name), name.endsWith(QLatin1String(".mp4"))});
  }
  return all;
}

/** Every one left, in the order plan gives them, as "a b c". */
QString rest(AheadPlan& plan, bool video = false) {
  QStringList names;
  for (QUrl next = plan.take(video); !next.isEmpty(); next = plan.take(video)) {
    names.append(next.fileName());
  }
  return names.join(QLatin1Char(' '));
}

/** Everything allows it. */
AheadConditions ready() {
  AheadConditions now;
  now.quick = true;
  now.bytes = 10;
  now.most_bytes = 100;
  now.since_asked = 10s;
  return now;
}

}  // namespace

class TestAheadPlan : public QObject {
  Q_OBJECT

 private slots:
  // What ThumbCache looks through: every one, given ahead or not.
  void allOfTheGallery() {
    AheadPlan plan;
    plan.setGallery(gallery({"a", "b.mp4", "c"}));
    plan.take(false);
    QCOMPARE(plan.sources(),
             (std::vector<QUrl>{url("a"), url("b.mp4"), url("c")}));
  }

  void outwardFromTheOneSeen() {
    AheadPlan plan;
    plan.setGallery(gallery({"a", "b", "c", "d", "e", "f"}));
    plan.seen(url(QStringLiteral("c")));
    QCOMPARE(rest(plan), QStringLiteral("c d b e a f"));
    QVERIFY(plan.take(false).isEmpty());
  }

  void followsTheScreen() {
    AheadPlan plan;
    plan.setGallery(gallery({"a", "b", "c", "d", "e"}));
    QCOMPARE(plan.take(false), url(QStringLiteral("a")));
    plan.seen(url(QStringLiteral("e")));
    QCOMPARE(plan.take(false), url(QStringLiteral("e")));
    QCOMPARE(plan.take(false), url(QStringLiteral("d")));
    plan.seen(url(
        QStringLiteral("elsewhere")));  // Not of the gallery: nothing changes.
    QCOMPARE(rest(plan), QStringLiteral("c b"));
  }

  // The pictures' thread leaves the videos to the decoder's.
  void eachKindToItsThread() {
    AheadPlan plan;
    plan.setGallery(gallery({"a.mp4", "b.png", "c.mp4", "d.png"}));
    plan.seen(url(QStringLiteral("b.png")));
    QCOMPARE(rest(plan), QStringLiteral("b.png d.png"));
    QCOMPARE(rest(plan, true), QStringLiteral("c.mp4 a.mp4"));
  }

  // The index walked again: the place is kept, and what was made isn't given
  // twice.
  void aNewGalleryKeepsThePlace() {
    AheadPlan plan;
    plan.setGallery(gallery({"a", "b", "c", "d"}));
    plan.seen(url(QStringLiteral("c")));
    QCOMPARE(plan.take(false), url(QStringLiteral("c")));
    plan.setGallery(gallery({"new", "a", "b", "c", "d"}));
    QCOMPARE(plan.take(false), url(QStringLiteral("d")));
    plan.giveBack(url(QStringLiteral("d")));
    QCOMPARE(plan.take(false), url(QStringLiteral("d")));
    plan.setGallery({});
    QVERIFY(plan.take(false).isEmpty());
    plan.setGallery(gallery({"a", "b"}));
    plan.restart();
    QCOMPARE(rest(plan), QStringLiteral("a b"));
  }

  void nowWhenNothingIsInTheWay() {
    QCOMPARE(aheadWait(ready()), std::optional(0ms));
  }

  void whatStopsIt() {
    AheadConditions now = ready();
    now.work_waiting = true;
    QVERIFY(!aheadWait(now));
    now = ready();
    now.playing = true;
    QVERIFY(!aheadWait(now));
    now = ready();
    now.quick = false;
    QVERIFY(!aheadWait(now));
    now = ready();
    now.pages_waiting = owl::media::thumbs::kAheadPagesWaiting;
    QVERIFY(!aheadWait(now));
  }

  // It never fills the budget: the sweep would remove other pages for it.
  void theDiskBudget() {
    AheadConditions now = ready();
    now.bytes = 100;
    QVERIFY(!aheadWait(now));
    now.bytes = std::nullopt;  // Not counted yet.
    QVERIFY(!aheadWait(now));
    now.bytes = 99;
    QCOMPARE(aheadWait(now), std::optional(0ms));
  }

  void offTheScreenOnlyWhileCharging() {
    AheadConditions now = ready();
    now.on_screen = false;
    QCOMPARE(aheadWait(now), std::optional(0ms));
    now.stopped_off_screen = true;
    QVERIFY(!aheadWait(now));
    now.on_screen = true;
    QCOMPARE(aheadWait(now), std::optional(0ms));
  }

  // Scrolling, or a hot phone: later, by itself.
  void waitsForTheListAndTheHeat() {
    AheadConditions now = ready();
    now.since_asked = 1s;
    QCOMPARE(aheadWait(now), std::optional(2000ms));
    now.rest = 60s;
    QCOMPARE(aheadWait(now), std::optional(60000ms));
  }
};

QTEST_GUILESS_MAIN(TestAheadPlan)
#include "tst_aheadplan.moc"

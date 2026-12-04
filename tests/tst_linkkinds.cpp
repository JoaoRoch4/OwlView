// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>

#include "linkkinds.h"

namespace {

QUrl link(const char* text) { return QUrl(QString::fromUtf8(text)); }

}  // namespace

class TestLinkKinds : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
        .removeRecursively();
  }

  // A site's files and its pages apart; YouTube as one.
  void keysAreTheSiteAndItsFirstFolder() {
    QCOMPARE(owl::connection::link::LinkKinds::keyOf(
                 link("https://rule34video.com/get_file/58/x/"
                      "3127200_1080p.mp4/?download=true")),
             QStringLiteral("rule34video.com/get_file"));
    QCOMPARE(owl::connection::link::LinkKinds::keyOf(
                 link("https://rule34video.com/videos/3127200/goddess/")),
             QStringLiteral("rule34video.com/videos"));
    QCOMPARE(
        owl::connection::link::LinkKinds::keyOf(link("https://CDN.Test/Get/1")),
        QStringLiteral("cdn.test/Get"));
    for (const char* text :
         {"https://www.youtube.com/watch?v=a", "https://youtu.be/b",
          "https://music.youtube.com/watch?v=c"}) {
      QCOMPARE(owl::connection::link::LinkKinds::keyOf(link(text)),
               QStringLiteral("youtube"));
    }
  }

  // rule34's and rule34video's links name their file: direct, nothing learnt.
  void aFileNameIsDirect() {
    owl::connection::link::LinkKinds kinds;
    QCOMPARE(kinds.kindOf(link(
                 "https://api-cdn-mp4.rule34.xxx/images/1234/abcd.mp4?5678")),
             owl::connection::link::LinkKinds::Kind::kDirect);
    QCOMPARE(kinds.kindOf(link("https://rule34video.com/get_file/58/x/"
                               "3127200_1080p.mp4/?download=true")),
             owl::connection::link::LinkKinds::Kind::kDirect);
    QCOMPARE(kinds.kindOf(link("https://vimeo.com/76979871")),
             owl::connection::link::LinkKinds::Kind::kPage);
  }

  void directIsLearntPerFolder() {
    owl::connection::link::LinkKinds kinds;
    kinds.learnDirect(link("https://cdn.test/get/123"));
    QCOMPARE(kinds.kindOf(link("https://cdn.test/get/456")),
             owl::connection::link::LinkKinds::Kind::kDirect);
    QCOMPARE(kinds.kindOf(link("https://cdn.test/videos/9")),
             owl::connection::link::LinkKinds::Kind::kPage);
    kinds.forget(link("https://cdn.test/get/789"));
    QCOMPARE(kinds.kindOf(link("https://cdn.test/get/456")),
             owl::connection::link::LinkKinds::Kind::kPage);
  }

  // YouTube's challenge, once needed, is solved first for a day, then the
  // attempt without it is tried again.
  void aChallengeHoldsForADay() {
    qint64 now = 1'000'000;
    owl::connection::link::LinkKinds kinds;
    kinds.setClockForTesting([&now] { return now; });
    kinds.learnChallenge(link("https://www.youtube.com/watch?v=a"));
    QCOMPARE(kinds.kindOf(link("https://youtu.be/b")),
             owl::connection::link::LinkKinds::Kind::kChallenge);
    now += owl::connection::link::LinkKinds::kChallengeLifeS - 1;
    QCOMPARE(kinds.kindOf(link("https://youtu.be/b")),
             owl::connection::link::LinkKinds::Kind::kChallenge);
    now += 2;
    QCOMPARE(kinds.kindOf(link("https://youtu.be/b")),
             owl::connection::link::LinkKinds::Kind::kPage);
    kinds.learnChallenge(link("https://youtu.be/b"));
    kinds.forget(link("https://m.youtube.com/watch?v=c"));
    QCOMPARE(kinds.kindOf(link("https://youtu.be/b")),
             owl::connection::link::LinkKinds::Kind::kPage);
  }

  // links.json in the app's cache: what was learnt comes back next run.
  void keptAcrossRuns() {
    const auto clock = [] { return qint64{2'000'000}; };
    {
      owl::connection::link::LinkKinds kinds;
      kinds.setClockForTesting(clock);
      kinds.learnDirect(link("https://cdn.test/get/1"));
      kinds.learnChallenge(link("https://youtu.be/a"));
    }
    QVERIFY(QFile::exists(
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
        QStringLiteral("/links.json")));
    owl::connection::link::LinkKinds again;
    again.setClockForTesting(clock);
    QCOMPARE(again.kindOf(link("https://cdn.test/get/2")),
             owl::connection::link::LinkKinds::Kind::kDirect);
    QCOMPARE(again.kindOf(link("https://youtu.be/b")),
             owl::connection::link::LinkKinds::Kind::kChallenge);
  }
};

QTEST_GUILESS_MAIN(TestLinkKinds)
#include "tst_linkkinds.moc"

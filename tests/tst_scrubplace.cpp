// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>

#include "scrubplace.h"

namespace {

const QString kVideo = QStringLiteral("video");
const QString kOther = QStringLiteral("other");

}  // namespace

// Where a video scrubbed on its thumbnail starts (the user's request of
// 2026-11-18: "iniciando o vídeo no momento do scrub", "salvando a posição
// aparecendo um botão de voltar"): at the scrub's place, once, with the
// way back to the position it had saved.
class TestScrubPlace : public QObject {
  Q_OBJECT

 private slots:
  // Played after a scrub: from the scrub's place, and the button goes back
  // to the saved position.
  void aScrubbedVideoStartsThere() {
    owl::media::thumbs::ScrubPlace place;
    place.keep(kVideo, 40'000, 1'000);
    const auto start = place.take(kVideo, 12'000, 2'000);
    QVERIFY(start.has_value());
    QCOMPARE(start->at, qint64{40'000});
    QCOMPARE(start->back_to, qint64{12'000});
  }

  // Used once: the next time it plays from its saved position.
  void thePlaceIsUsedOnce() {
    owl::media::thumbs::ScrubPlace place;
    place.keep(kVideo, 40'000, 1'000);
    QVERIFY(place.take(kVideo, 0, 2'000).has_value());
    QVERIFY(!place.take(kVideo, 0, 3'000).has_value());
  }

  // Another video doesn't take it, nor drop it.
  void onlyThatVideoTakesIt() {
    owl::media::thumbs::ScrubPlace place;
    place.keep(kVideo, 40'000, 1'000);
    QVERIFY(!place.take(kOther, 0, 2'000).has_value());
    QVERIFY(place.take(kVideo, 0, 3'000).has_value());
  }

  // A newer scrub, of any video, replaces it.
  void theNewestScrubCounts() {
    owl::media::thumbs::ScrubPlace place;
    place.keep(kVideo, 40'000, 1'000);
    place.keep(kOther, 5'000, 2'000);
    QVERIFY(!place.take(kVideo, 0, 3'000).has_value());
    QCOMPARE(place.take(kOther, 0, 3'000)->at, qint64{5'000});
  }

  // Played long after the scrub, the video starts where it was saved.
  void anOldScrubIsForgotten() {
    owl::media::thumbs::ScrubPlace place;
    place.keep(kVideo, 40'000, 0);
    QVERIFY(!place.take(kVideo, 0, owl::media::thumbs::ScrubPlace::kLifeMs + 1)
                 .has_value());
  }

  // Nothing to go back to when the saved position is about the same.
  void noWayBackToTheSamePlace() {
    owl::media::thumbs::ScrubPlace place;
    place.keep(kVideo, 40'000, 0);
    QCOMPARE(place.take(kVideo, 39'000, 1'000)->back_to, qint64{-1});
    place.keep(kVideo, 40'000, 0);
    // Never saved: back to the start.
    QCOMPARE(place.take(kVideo, 0, 1'000)->back_to, qint64{0});
  }
};

QTEST_MAIN(TestScrubPlace)
#include "tst_scrubplace.moc"

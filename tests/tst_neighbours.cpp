// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

#include "neighbours.h"
#include "playlistmodel.h"
#include "thumbservice.h"

using owl::library::playlist::PlaylistModel;
using owl::media::playback::Neighbours;
using owl::media::thumbs::ThumbService;

namespace {

QUrl file(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral("/m/") + QLatin1String(name));
}

}  // namespace

// What the player warms up around the entry on show (the user, 2026-12-20:
// "já pré-carrega a próxima imagem ou vídeo para ela não ficar piscando
// quando você dá swipe"): the next and the previous entry, picked once, and
// played as picked.
class TestNeighbours : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // A picture is warmed up as itself; a video by its thumbnail, its cover
  // until its first frame; an SVG not at all (VectorImage draws it).
  void picturesAndCoversAround() {
    PlaylistModel queue;
    queue.clear();
    queue.append({file("a.jpg"), file("b.mp4"), file("c.png"), file("d.svg")});
    queue.setCurrentIndex(2);
    Neighbours around;
    around.setQueue(&queue);
    QCOMPARE(around.nextPicture(), QUrl());
    QCOMPARE(around.nextCover(), QUrl());
    QCOMPARE(around.previousPicture(), QUrl());
    QCOMPARE(around.previousCover(), ThumbService::imageUrl(file("b.mp4")));
    // The SVG is there, though with nothing to warm up.
    QVERIFY(around.hasNext() && around.hasPrevious());
    queue.setCurrentIndex(3);
    QVERIFY(!around.hasNext() && around.hasPrevious());
    queue.setCurrentIndex(2);

    QSignalSpy changed(&around, &Neighbours::changed);
    queue.setCurrentIndex(1);
    QVERIFY(changed.count() > 0);
    QCOMPARE(around.nextPicture(), file("c.png"));
    QCOMPARE(around.previousPicture(), file("a.jpg"));
  }

  // An entry added after the last one is the next one at once.
  void followsTheQueue() {
    PlaylistModel queue;
    queue.clear();
    queue.append({file("a.jpg"), file("b.jpg")});
    queue.setCurrentIndex(1);
    Neighbours around;
    around.setQueue(&queue);
    QCOMPARE(around.nextPicture(), QUrl());
    QCOMPARE(around.takeNext(), -1);
    queue.append({file("c.jpg")});
    QCOMPARE(around.nextPicture(), file("c.jpg"));
    QCOMPARE(around.takeNext(), 2);
  }

  // With shuffle on, the queue answers another entry each time it is
  // asked: the one warmed up is the one that plays.
  void shufflePlaysWhatItWarmedUp() {
    PlaylistModel queue;
    queue.clear();
    QList<QUrl> sources;
    for (int i = 0; i < 20; ++i) {
      sources.append(file(qPrintable(QStringLiteral("p%1.jpg").arg(i))));
    }
    queue.append(sources);
    queue.setCurrentIndex(0);
    queue.setShuffle(true);
    Neighbours around;
    around.setShuffle(true);
    around.setQueue(&queue);
    const QUrl warmed = around.nextPicture();
    QVERIFY(!warmed.isEmpty());
    QVERIFY(warmed != file("p0.jpg"));
    for (int i = 0; i < 5; ++i) {
      QCOMPARE(queue.source(around.takeNext()), warmed);
    }
    // An entry added elsewhere keeps the pick.
    queue.append({file("z.jpg")});
    QCOMPARE(around.nextPicture(), warmed);
  }

  // The pick removed: the queue's own next one.
  void aRemovedPickFallsBackToTheQueue() {
    PlaylistModel queue;
    queue.clear();
    queue.append({file("a.jpg"), file("b.jpg"), file("c.jpg")});
    queue.setCurrentIndex(0);
    Neighbours around;
    around.setQueue(&queue);
    QCOMPARE(around.nextPicture(), file("b.jpg"));
    queue.remove(1);
    QCOMPARE(around.nextPicture(), file("c.jpg"));
    QCOMPARE(queue.source(around.takeNext()), file("c.jpg"));
  }

  void noQueueNothingAround() {
    Neighbours around;
    QCOMPARE(around.nextPicture(), QUrl());
    QCOMPARE(around.takeNext(), -1);
    QCOMPARE(around.takePrevious(), -1);
  }
};

QTEST_MAIN(TestNeighbours)
#include "tst_neighbours.moc"

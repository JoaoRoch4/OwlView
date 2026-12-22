// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QTest>
#include <QUrl>

#include "videocover.h"

using owl::media::playback::VideoCover;

namespace {

const QUrl kThumb(QStringLiteral("image://thumb/YQ"));

}  // namespace

// A swiped-to video's thumbnail over the frame until its first frame
// decodes, in place of the black between two videos (the user, 2026-12-20:
// "para ela não ficar piscando quando você dá swipe").
class TestVideoCover : public QObject {
  Q_OBJECT

 private slots:
  void coversUntilAFrame() {
    VideoCover cover;
    QSignalSpy changed(&cover, &VideoCover::sourceChanged);
    cover.waitFor(kThumb);
    QCOMPARE(cover.source(), kThumb);
    QCOMPARE(changed.count(), 1);
    cover.frame(true);
    QCOMPARE(cover.source(), QUrl());
    QCOMPARE(changed.count(), 2);
  }

  // The empty frame a player sends when its source changes is no frame.
  void anEmptyFrameKeepsIt() {
    VideoCover cover;
    cover.waitFor(kThumb);
    cover.frame(false);
    QCOMPARE(cover.source(), kThumb);
  }

  // A picture, or nothing on show: no cover.
  void clearTakesItAway() {
    VideoCover cover;
    cover.waitFor(kThumb);
    cover.clear();
    QCOMPARE(cover.source(), QUrl());
    QSignalSpy changed(&cover, &VideoCover::sourceChanged);
    cover.frame(true);
    QCOMPARE(changed.count(), 0);
  }
};

QTEST_MAIN(TestVideoCover)
#include "tst_videocover.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QStandardPaths>
#include <QTest>
#include <QUrl>

#include "playlistmodel.h"

class TestPlaylistModel : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void appendThenNextWrapsOnlyWithLoop() {
    PlaylistModel model;
    model.clear();
    model.append(
        {QUrl::fromLocalFile("/m/a.mp4"), QUrl::fromLocalFile("/m/b.mp4")});
    model.setCurrentIndex(1);
    QCOMPARE(model.nextIndex(), -1);
    model.setLoop(true);
    QCOMPARE(model.nextIndex(), 0);
  }
};

QTEST_MAIN(TestPlaylistModel)
#include "tst_playlistmodel.moc"

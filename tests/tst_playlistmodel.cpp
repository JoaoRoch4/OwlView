// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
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

  // The player's X (PlayerSession::close): no current entry, all kept and
  // saved so.
  void noCurrentEntryKeepsThemAll() {
    PlaylistModel model;
    model.append(
        {QUrl::fromLocalFile("/m/a.mp4"), QUrl::fromLocalFile("/m/b.mp4")});
    model.setCurrentIndex(1);
    QSignalSpy changed(&model, &PlaylistModel::changed);
    model.setCurrentIndex(-1);
    QCOMPARE(model.currentIndex(), -1);
    QCOMPARE(model.count(), 2);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(model.snapshot().current, -1);
    QCOMPARE(model.snapshot().entries.size(), size_t{2});
  }

  // The kind and extension roles (worked out once per entry since
  // 2026-10-24, from the file name as before).
  void rolesTellTheKindAndExtension() {
    PlaylistModel model;
    model.append({QUrl::fromLocalFile("/m/a.MP4"),
                  QUrl::fromLocalFile("/m/b.mp3"),
                  QUrl::fromLocalFile("/m/c.png"),
                  QUrl("https://www.youtube.com/watch?v=x")});
    const auto role = [&model](int row, int role) {
      return model.data(model.index(row), role);
    };
    QCOMPARE(role(0, PlaylistModel::kKindRole).toString(), "video");
    QCOMPARE(role(0, PlaylistModel::kExtRole).toString(), "mp4");
    QVERIFY(role(0, PlaylistModel::kIsMovieRole).toBool());
    QCOMPARE(role(1, PlaylistModel::kKindRole).toString(), "audio");
    QCOMPARE(role(1, PlaylistModel::kExtRole).toString(), "mp3");
    QVERIFY(!role(1, PlaylistModel::kIsMovieRole).toBool());
    QCOMPARE(role(2, PlaylistModel::kKindRole).toString(), "image");
    QCOMPARE(role(2, PlaylistModel::kExtRole).toString(), "png");
    QCOMPARE(role(3, PlaylistModel::kKindRole).toString(), "link");
    // The design's badge for a link (README §15).
    QCOMPARE(role(3, PlaylistModel::kExtRole).toString(), "mp4");
    QVERIFY(role(3, PlaylistModel::kIsMovieRole).toBool());
  }
};

QTEST_MAIN(TestPlaylistModel)
#include "tst_playlistmodel.moc"

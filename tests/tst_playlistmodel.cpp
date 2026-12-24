// SPDX-License-Identifier: BSD-3-Clause

#include <QDateTime>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "mediadb.h"
#include "playlistmodel.h"

class TestPlaylistModel : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // The file browser's ✓ for the playlist + adds to (the user's report of
  // 2026-11-16: a file added to another playlist showed ✓ in a new one).
  void holdsAFileOrSomethingInAFolder() {
    owl::library::playlist::PlaylistModel model;
    model.clear();
    model.append({QUrl::fromLocalFile(QStringLiteral("/m/Movies/a.mp4")),
                  QUrl(QStringLiteral("https://x.test/v"))});
    QVERIFY(
        model.holds(QUrl::fromLocalFile(QStringLiteral("/m/Movies/a.mp4"))));
    QVERIFY(model.holds(QUrl::fromLocalFile(QStringLiteral("/m/Movies"))));
    QVERIFY(model.holds(QUrl(QStringLiteral("https://x.test/v"))));
    QVERIFY(
        !model.holds(QUrl::fromLocalFile(QStringLiteral("/m/Movies/b.mp4"))));
    // "Movies" isn't "Movies2".
    QVERIFY(!model.holds(QUrl::fromLocalFile(QStringLiteral("/m/Movies2"))));
    QVERIFY(!model.holds(QUrl::fromLocalFile(QStringLiteral("/m/Music"))));
    // Another playlist holds nothing of this one's.
    owl::library::playlist::PlaylistModel other;
    other.clear();
    QVERIFY(
        !other.holds(QUrl::fromLocalFile(QStringLiteral("/m/Movies/a.mp4"))));
  }

  // Many files ticked at once (Selection, 2026-12-24): only the ones it
  // doesn't have, each once.
  void appendNewSkipsWhatItHas() {
    owl::library::playlist::PlaylistModel model;
    model.clear();
    const QUrl a = QUrl::fromLocalFile(QStringLiteral("/m/a.mp4"));
    const QUrl b = QUrl::fromLocalFile(QStringLiteral("/m/b.mp4"));
    const QUrl c = QUrl::fromLocalFile(QStringLiteral("/m/c.mp4"));
    model.append({a});
    QCOMPARE(model.appendNew({b, a, b, c}), 2);
    QCOMPARE(model.count(), 3);
    QCOMPARE(model.source(1), b);
    QCOMPARE(model.source(2), c);
    QCOMPARE(model.appendNew({a, c}), 0);
    QCOMPARE(model.count(), 3);
  }

  void appendThenNextWrapsOnlyWithLoop() {
    owl::library::playlist::PlaylistModel model;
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
    owl::library::playlist::PlaylistModel model;
    model.append(
        {QUrl::fromLocalFile("/m/a.mp4"), QUrl::fromLocalFile("/m/b.mp4")});
    model.setCurrentIndex(1);
    QSignalSpy changed(&model, &owl::library::playlist::PlaylistModel::changed);
    model.setCurrentIndex(-1);
    QCOMPARE(model.currentIndex(), -1);
    QCOMPARE(model.count(), 2);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(model.snapshot().current, -1);
    QCOMPARE(model.snapshot().entries.size(), size_t{2});
  }

  // After the X the playlist still knows where it was: playing it again goes
  // on from there, also after a save and a restore (2026-10-25: it started
  // from the first entry, and a saved -1 read back as the first).
  void closedPlaylistResumesWhereItWas() {
    owl::library::playlist::PlaylistModel model;
    model.append({QUrl::fromLocalFile("/m/a.mp4"),
                  QUrl::fromLocalFile("/m/b.mp4"),
                  QUrl::fromLocalFile("/m/c.mp4")});
    QCOMPARE(model.resumeIndex(), 0);
    model.setCurrentIndex(1);
    model.setCurrentIndex(-1);
    QCOMPARE(model.resumeIndex(), 1);
    owl::library::playlist::PlaylistModel restored;
    restored.restore(model.snapshot());
    QCOMPARE(restored.currentIndex(), -1);
    QCOMPARE(restored.resumeIndex(), 1);
  }

  // The entry played last follows a reorder; one removed means the start.
  void resumeFollowsTheEntry() {
    owl::library::playlist::PlaylistModel model;
    model.append({QUrl::fromLocalFile("/m/a.mp4"),
                  QUrl::fromLocalFile("/m/b.mp4"),
                  QUrl::fromLocalFile("/m/c.mp4")});
    model.setCurrentIndex(2);
    model.setCurrentIndex(-1);
    model.reverse();
    QCOMPARE(model.resumeIndex(), 0);
    model.remove(0);
    QCOMPARE(model.resumeIndex(), 0);
    QCOMPARE(owl::library::playlist::PlaylistModel().resumeIndex(), -1);
  }

  // Where the drawer's list stood: by entry, through moves and a save, and
  // announced (PlaylistLibrary saves it) without a changed().
  void viewTopIsKeptByEntry() {
    owl::library::playlist::PlaylistModel model;
    model.append({QUrl::fromLocalFile("/m/a.mp4"),
                  QUrl::fromLocalFile("/m/b.mp4"),
                  QUrl::fromLocalFile("/m/c.mp4")});
    QCOMPARE(model.viewTop(), -1);
    QSignalSpy top(&model,
                   &owl::library::playlist::PlaylistModel::viewTopChanged);
    QSignalSpy changed(&model, &owl::library::playlist::PlaylistModel::changed);
    model.setViewTop(2);
    model.setViewTop(2);
    QCOMPARE(top.count(), 1);
    QCOMPARE(changed.count(), 0);
    model.move(2, 0);
    QCOMPARE(model.viewTop(), 0);
    owl::library::playlist::PlaylistModel restored;
    restored.restore(model.snapshot());
    QCOMPARE(restored.viewTop(), 0);
    QCOMPARE(restored.source(0), QUrl::fromLocalFile("/m/c.mp4"));
    model.remove(0);
    QCOMPARE(model.viewTop(), -1);
  }

  // A file renamed keeps its places.
  void relocateMovesTheKeptEntries() {
    owl::library::playlist::PlaylistModel model;
    model.append(
        {QUrl::fromLocalFile("/m/a.mp4"), QUrl::fromLocalFile("/m/b.mp4")});
    model.setCurrentIndex(1);
    model.setCurrentIndex(-1);
    model.setViewTop(1);
    model.relocate(QUrl::fromLocalFile("/m/b.mp4"),
                   QUrl::fromLocalFile("/m/z.mp4"));
    QCOMPARE(model.resumeIndex(), 1);
    QCOMPARE(model.viewTop(), 1);
  }

  // The kind and extension roles (worked out once per entry since
  // 2026-10-24, from the file name as before).
  void rolesTellTheKindAndExtension() {
    owl::library::playlist::PlaylistModel model;
    model.append({QUrl::fromLocalFile("/m/a.MP4"),
                  QUrl::fromLocalFile("/m/b.mp3"),
                  QUrl::fromLocalFile("/m/c.png"),
                  QUrl("https://www.youtube.com/watch?v=x")});
    const auto role = [&model](int row, int role) {
      return model.data(model.index(row), role);
    };
    QCOMPARE(role(0, owl::library::playlist::PlaylistModel::kKindRole).toInt(),
             owl::media::formats::ItemKind::Video);
    QCOMPARE(
        role(0, owl::library::playlist::PlaylistModel::kExtRole).toString(),
        "mp4");
    QVERIFY(
        role(0, owl::library::playlist::PlaylistModel::kIsMovieRole).toBool());
    QCOMPARE(role(1, owl::library::playlist::PlaylistModel::kKindRole).toInt(),
             owl::media::formats::ItemKind::Audio);
    QCOMPARE(
        role(1, owl::library::playlist::PlaylistModel::kExtRole).toString(),
        "mp3");
    QVERIFY(
        !role(1, owl::library::playlist::PlaylistModel::kIsMovieRole).toBool());
    QCOMPARE(role(2, owl::library::playlist::PlaylistModel::kKindRole).toInt(),
             owl::media::formats::ItemKind::Image);
    QCOMPARE(
        role(2, owl::library::playlist::PlaylistModel::kExtRole).toString(),
        "png");
    QCOMPARE(role(3, owl::library::playlist::PlaylistModel::kKindRole).toInt(),
             owl::media::formats::ItemKind::Link);
    // The design's badge for a link (README §15).
    QCOMPARE(
        role(3, owl::library::playlist::PlaylistModel::kExtRole).toString(),
        "mp4");
    QVERIFY(
        role(3, owl::library::playlist::PlaylistModel::kIsMovieRole).toBool());
  }

  // The playlist panel's sort by date (size, folder) takes what the app's
  // database keeps (MediaDb, which the walks fill) and stats only the files
  // it doesn't hold, so the tap reads no file of the shared storage on the
  // GUI thread (S6, docs/otimizacoes-2026-10-25.md): here the database says
  // a.mp4 is the newest, the file says the oldest.
  void sortTakesTheDatabasesFacts() {
    QTemporaryDir dir;
    const auto make = [&dir](const char* name, int seconds_ago) {
      const QString path = dir.filePath(QLatin1String(name));
      QFile file(path);
      if (file.open(QIODevice::WriteOnly)) {
        file.write("x");
        file.setFileTime(QDateTime::currentDateTime().addSecs(-seconds_ago),
                         QFileDevice::FileModificationTime);
      }
      return QUrl::fromLocalFile(path);
    };
    const QUrl a = make("a.mp4", 300);
    const QUrl b = make("b.mp4", 100);
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    QVERIFY(db.isOpen());
    owl::library::FileFacts newest;
    newest.size = 1;
    newest.modified = QDateTime::currentMSecsSinceEpoch();
    newest.folder = dir.path();
    db.putFiles({{a.toLocalFile(), newest}});
    owl::library::playlist::PlaylistModel list;
    list.append({a, b});
    list.sort(owl::library::MediaList::ByDate, true);  // Oldest first.
    QCOMPARE(list.source(0), b);
    QCOMPARE(list.source(1), a);
  }
};

QTEST_MAIN(TestPlaylistModel)
#include "tst_playlistmodel.moc"

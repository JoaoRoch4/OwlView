// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include "boardlogins.h"
#include "mediadb.h"
#include "mediaindex.h"
#include "posttags.h"
#include "searchquery.h"
#include "tagscan.h"

namespace {

namespace post = owl::library::post;

/** The one file the fake reader finds tags inside, by name. */
constexpr char kTaggedName[] = "a.mp4";

/** readFileTags() for the tests: character:y inside a.mp4, else none. */
QList<post::PostTag> fakeReader(const QString& path) {
  if (QFileInfo(path).fileName() == QLatin1String(kTaggedName)) {
    return {{QStringLiteral("character"), QStringLiteral("y")}};
  }
  return {};
}

void touch(const QString& path) {
  QDir().mkpath(QFileInfo(path).absolutePath());
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
}

/** The app's singletons a run reads, in a temporary folder. */
struct Scene {
  QTemporaryDir dir;
  owl::library::database::MediaDb db{dir.filePath(QStringLiteral("media.db"))};
  // No key: the API is never asked.
  owl::connection::gallery::BoardLogins logins;
  owl::jobs::TagScan scan{nullptr};
  QString tree = dir.filePath(QStringLiteral("tree"));

  Scene() {
    scan.setTagReader(&fakeReader);
    touch(tree + QStringLiteral("/deep/1/2/3/4/a.mp4"));
    touch(tree + QStringLiteral("/b.jpg"));
    touch(tree + QStringLiteral("/x/c.webm"));
    scan.setFolder(tree);
  }

  /** scanFolder(), waited for. */
  bool runFolder() {
    QSignalSpy ended(&scan, &owl::jobs::TagScan::scanEnded);
    scan.scanFolder();
    return ended.wait(10000);
  }
};

QStringList foundBy(const owl::library::database::MediaDb& db,
                    const QString& query) {
  QStringList paths;
  for (const auto& medium :
       db.candidates(owl::library::search::SearchQuery::parse(query), {}, 50)) {
    paths.append(QFileInfo(medium.path).fileName());
  }
  return paths;
}

/** The database's tags as "type:name". */
QStringList tagNames(const owl::library::database::MediaDb& db) {
  QStringList names;
  for (const auto& entry : db.allTags()) {
    names.append(entry.ns + QLatin1Char(':') + entry.name);
  }
  return names;
}

}  // namespace

class TestTagScan : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
    // The keys a test gave BoardLogins (its boards.bin, not QSettings):
    // the next run would start with them.
    QFile::remove(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
        QStringLiteral("/boards.bin"));
  }

  // Every level down; the tags inside a file go to the database, and the
  // search finds the file though the index (3 levels) never would.
  void folderScanReadsEmbeddedTags() {
    Scene scene;
    QVERIFY(scene.runFolder());
    QVERIFY(!scene.scan.running());
    QCOMPARE(scene.scan.total(), 3);
    QCOMPARE(scene.scan.checked(), 3);
    QCOMPARE(scene.scan.tagged(), 1);
    const QString deep = scene.tree + QStringLiteral("/deep/1/2/3/4/a.mp4");
    QCOMPARE(scene.db.tagsOf({deep}).value(deep),
             QList<post::PostTag>(
                 {{QStringLiteral("character"), QStringLiteral("y")}}));
    QCOMPARE(foundBy(scene.db, QStringLiteral("y")),
             QStringList({QStringLiteral("a.mp4")}));
  }

  // Without rule34's key the run still reads the tags inside the files,
  // and the others stay without tags.
  void withoutKeyOnlyTagsInside() {
    Scene scene;
    QVERIFY(!scene.scan.hasKey());
    QVERIFY(scene.runFolder());
    const QString other = scene.tree + QStringLiteral("/b.jpg");
    QVERIFY(scene.db.tagsOf({other}).value(other).isEmpty());
  }

  // A second run reads nothing again: the tags are there, or the file is
  // the same as when it was read.
  void aSecondRunReadsNothingAgain() {
    Scene scene;
    QVERIFY(scene.runFolder());
    QVERIFY(scene.runFolder());
    QCOMPARE(scene.scan.checked(), 3);
    QCOMPARE(scene.scan.tagged(), 0);
  }

  // Stop during the walk of a big tree: over within a second.
  void stopDuringWalk() {
    Scene scene;
    for (int i = 0; i < 2000; ++i) {
      QVERIFY(QDir().mkpath(scene.tree +
                            QStringLiteral("/many/%1/%2").arg(i % 40).arg(i)));
    }
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.scan.scanFolder();
    QVERIFY(scene.scan.running());
    scene.scan.stop();
    QVERIFY(ended.wait(1000));
    QVERIFY(!scene.scan.running());
  }

  // A file gone since it was listed counts as checked, with no tags.
  void vanishedFileCountsAsChecked() {
    Scene scene;
    const QString gone = scene.tree + QStringLiteral("/gone/a.mp4");
    scene.scan.setSource([gone] { return QStringList{gone}; });
    QVERIFY(scene.logins.setApiKey(
        QStringLiteral("rule34.xxx"),
        QStringLiteral("&api_key=") +
            QStringLiteral("0123456789abcdef").repeated(8) +
            QStringLiteral("&user_id=42")));
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    // start() asks the API only for a file with a post's name: none here.
    scene.scan.start();
    QVERIFY(ended.wait(5000));
    QCOMPARE(scene.scan.checked(), 1);
    QCOMPARE(scene.scan.tagged(), 0);
  }

  // "Redo all": a new database (the old one kept as media.db.bak), then the
  // folder's scan into it. Without an index the scan starts at once.
  void redoAllStartsOver() {
    Scene scene;
    const QString other = scene.dir.filePath(QStringLiteral("other.mp4"));
    QVERIFY(scene.db.putFileTags(
        other, 1, {{QStringLiteral("artist"), QStringLiteral("old")}}));
    QVERIFY(tagNames(scene.db).contains(QStringLiteral("artist:old")));
    scene.scan.setIndex(nullptr);
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.scan.redoAll();
    QVERIFY(scene.scan.running());
    QVERIFY(ended.wait(10000));
    QCOMPARE(ended.count(), 1);
    QVERIFY(!scene.scan.running());
    const QStringList names = tagNames(scene.db);
    QVERIFY(!names.contains(QStringLiteral("artist:old")));
    QVERIFY(names.contains(QStringLiteral("character:y")));
    QVERIFY(QFile::exists(scene.dir.filePath(QStringLiteral("media.db.bak"))));
    QCOMPARE(scene.scan.checked(), 3);
    QCOMPARE(scene.scan.tagged(), 1);
  }

  // Redo thumbnails' part: what was read off the files goes and is read
  // again, in the same database, where the posts downloaded stay.
  void refileKeepsThePosts() {
    Scene scene;
    const QString other = scene.dir.filePath(QStringLiteral("other.mp4"));
    QVERIFY(scene.db.putFileTags(
        other, 1, {{QStringLiteral("artist"), QStringLiteral("old")}}));
    owl::library::database::MediaDb::KeptPost kept;
    kept.path = scene.tree + QStringLiteral("/b.jpg");
    kept.info.post = QUrl(QStringLiteral("https://x.test/post/1"));
    kept.info.site = QStringLiteral("x.test");
    kept.info.id = QStringLiteral("1");
    kept.info.tags = {{QStringLiteral("series"), QStringLiteral("kept")}};
    QVERIFY(scene.db.putPost(kept));
    owl::library::database::MediaIndex index({scene.tree});
    scene.scan.setIndex(&index);
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.scan.refile();
    QVERIFY(scene.scan.running());
    QVERIFY(ended.wait(10000));
    QCOMPARE(ended.count(), 1);
    const QStringList names = tagNames(scene.db);
    QVERIFY(!names.contains(QStringLiteral("artist:old")));
    QVERIFY(names.contains(QStringLiteral("character:y")));
    QVERIFY(names.contains(QStringLiteral("series:kept")));
    QVERIFY(scene.db.postByUrl(kept.info.post).has_value());
    QVERIFY(!scene.db.file(other).has_value());
    QVERIFY(scene.db.file(kept.path).has_value());
    QVERIFY(!QFile::exists(scene.dir.filePath(QStringLiteral("media.db.bak"))));
    QCOMPARE(scene.scan.checked(), 3);
  }

  // Asked during a scan, it comes after it, once.
  void refileDuringAScan() {
    Scene scene;
    scene.scan.setIndex(nullptr);
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.scan.scanFolder();
    scene.scan.refile();
    QVERIFY(ended.wait(10000));
    QTRY_VERIFY(!scene.scan.running());
    QVERIFY(!ended.wait(200));
    QCOMPARE(ended.count(), 1);
    QVERIFY(tagNames(scene.db).contains(QStringLiteral("character:y")));
  }

  // With the index, its walk goes first, into the new database; the
  // folder's scan after it.
  void redoAllWaitsForTheIndex() {
    Scene scene;
    owl::library::database::MediaIndex index({scene.tree});
    scene.scan.setIndex(&index);
    QSignalSpy walked(&index, &owl::library::database::MediaIndex::changed);
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.scan.redoAll();
    QVERIFY(ended.wait(10000));
    QVERIFY(walked.count() >= 1);
    QCOMPARE(scene.scan.total(), 3);
    QVERIFY(tagNames(scene.db).contains(QStringLiteral("character:y")));
  }

  // Redo all while a scan goes: the scan stops first, and one scan ends.
  void redoAllDuringAScan() {
    Scene scene;
    scene.scan.setIndex(nullptr);
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.scan.scanFolder();
    scene.scan.redoAll();
    QVERIFY(ended.wait(10000));
    QTRY_VERIFY(!scene.scan.running());
    QVERIFY(QFile::exists(scene.dir.filePath(QStringLiteral("media.db.bak"))));
    QVERIFY(tagNames(scene.db).contains(QStringLiteral("character:y")));
  }

  // Stop between the new database and the scan: no scan, one end.
  void stopDuringRedo() {
    Scene scene;
    owl::library::database::MediaIndex index({scene.tree});
    scene.scan.setIndex(&index);
    QSignalSpy ended(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.scan.redoAll();
    scene.scan.stop();
    QVERIFY(ended.wait(10000));
    // No second end, and no scan after it.
    QVERIFY(!ended.wait(300));
    QCOMPARE(ended.count(), 1);
    QVERIFY(!scene.scan.running());
    QCOMPARE(scene.scan.checked(), 0);
  }

  // A folder off the phone's own storage (an SD card) is refused, and the
  // one chosen before stays.
  void refusesForeignTree() {
    Scene scene;
    QSignalSpy refused(&scene.scan, &owl::jobs::TagScan::folderRefused);
    QVERIFY(!scene.scan.setFolderFromTree(QStringLiteral(
        "content://com.android.externalstorage.documents/tree/1234-5678%3A")));
    QCOMPARE(refused.count(), 1);
    QCOMPARE(scene.scan.folder(), scene.tree);
  }

  // The folder is kept for the next run of the app; "" is the whole
  // storage, with no name.
  void folderIsRemembered() {
    {
      Scene scene;
      QCOMPARE(scene.scan.folderName(), QStringLiteral("tree"));
    }
    QSettings settings;
    QVERIFY(settings.value(QStringLiteral("tagScan/folder"))
                .toString()
                .endsWith(QStringLiteral("/tree")));
    owl::jobs::TagScan again{nullptr};
    QVERIFY(again.folder().endsWith(QStringLiteral("/tree")));
    again.setFolder({});
    QVERIFY(again.folderName().isEmpty());
  }
};

QTEST_GUILESS_MAIN(TestTagScan)
#include "tst_tagscan.moc"

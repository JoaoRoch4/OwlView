// SPDX-License-Identifier: BSD-3-Clause

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QList>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <QUrl>
#include <algorithm>
#include <atomic>
#include <optional>

#include "entryorder.h"
#include "filetags.h"
#include "mediadb.h"
#include "mediaindex.h"
#include "mediakind.h"
#include "posttags.h"
#include "searchquery.h"
#include "tagfile.h"

namespace {

// Now, to the second (file times keep no more on some file systems).
QDateTime now() {
  return QDateTime::fromSecsSinceEpoch(QDateTime::currentSecsSinceEpoch());
}

// A one-byte file at path (its folders made), modified at modified if given.
void writeFile(const QString& path, const QDateTime& modified = QDateTime()) {
  QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  QCOMPARE(file.write("x"), 1);
  // Written before the time is set, or the write would set it again.
  QVERIFY(file.flush());
  if (modified.isValid()) {
    QVERIFY(file.setFileTime(modified, QFileDevice::FileModificationTime));
  }
}

QStringList namesOf(const QList<owl::library::database::IndexedMedia>& media) {
  QStringList names;
  for (const owl::library::database::IndexedMedia& medium : media)
    names.append(medium.name);
  return names;
}

// How many files countingReader() was asked to read.
std::atomic<int> g_reads = 0;

// A tag reader that counts what it reads: each file has the tag counted.
QList<owl::library::post::PostTag> countingReader(const QString&) {
  ++g_reads;
  return {{QString(), QStringLiteral("counted")}};
}

// The paths the search finds for query.
QStringList searchFinds(const owl::library::database::MediaDb& db,
                        const QString& query) {
  QStringList paths;
  for (const owl::library::database::MediaDb::Candidate& medium : db.candidates(
           owl::library::search::SearchQuery::parse(query), {}, 500)) {
    paths.append(medium.path);
  }
  return paths;
}

}  // namespace

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
class TestMediaIndex : public QObject {
  Q_OBJECT

 private slots:
  void findsOnlyMediaNewestFirst() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QDateTime today = now();
    writeFile(dir.filePath(QStringLiteral("a.mp4")), today.addDays(-1));
    writeFile(dir.filePath(QStringLiteral("b.txt")), today.addSecs(60));
    writeFile(dir.filePath(QStringLiteral("c.png")), today);
    writeFile(dir.filePath(QStringLiteral("sub/d.mkv")), today.addDays(-2));

    owl::library::database::MediaIndex index({dir.path()});
    QSignalSpy changed(&index, &owl::library::database::MediaIndex::changed);
    index.rescan();
    QTRY_COMPARE(changed.count(), 1);
    QVERIFY(!index.scanning());

    const QList<owl::library::database::IndexedMedia> media = index.media();
    // Not by name: d.mkv is the oldest.
    QCOMPARE(namesOf(media),
             QStringList({QStringLiteral("c.png"), QStringLiteral("a.mp4"),
                          QStringLiteral("d.mkv")}));
    const QString root = QFileInfo(dir.path()).absoluteFilePath();
    QCOMPARE(media.at(0).source,
             QUrl::fromLocalFile(root + QStringLiteral("/c.png")));
    QCOMPARE(media.at(0).folder, root);
    QCOMPARE(media.at(0).kind, owl::media::formats::MediaKind::kImage);
    QCOMPARE(media.at(0).size, 1);
    QCOMPARE(media.at(0).modified.toSecsSinceEpoch(), today.toSecsSinceEpoch());
    QCOMPARE(media.at(1).kind, owl::media::formats::MediaKind::kVideo);
    QCOMPARE(media.at(1).modified.toSecsSinceEpoch(),
             today.addDays(-1).toSecsSinceEpoch());
    QCOMPARE(media.at(2).folder, root + QStringLiteral("/sub"));
  }

  // What a walk finds goes into the app's database (MediaDb), from the
  // walk's thread: the drawer's sort by date, size or folder reads it, not
  // the files.
  void aWalkKeepsWhatItFoundInTheDatabase() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QDateTime today = now();
    writeFile(dir.filePath(QStringLiteral("a.mp4")), today);
    QTemporaryDir data;
    owl::library::database::MediaDb db(
        data.filePath(QStringLiteral("media.db")));
    owl::library::database::MediaIndex index({dir.path()});
    QSignalSpy changed(&index, &owl::library::database::MediaIndex::changed);
    index.rescan();
    QTRY_COMPARE(changed.count(), 1);
    const QString path =
        QFileInfo(dir.path()).absoluteFilePath() + QStringLiteral("/a.mp4");
    const std::optional<owl::library::FileFacts> kept = db.file(path);
    QVERIFY(kept.has_value());
    QCOMPARE(kept->size, 1);
    QCOMPARE(kept->modified / 1000, today.toSecsSinceEpoch());
    QCOMPARE(kept->folder, QFileInfo(dir.path()).absoluteFilePath());
  }

  // --- The tags inside the files (the search's task 13) ---

  // A picture writeTags() tagged (a download's): after a walk, its tags are
  // in the database and the search finds it by them.
  void importsEmbeddedTags() {
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("tagged.jpg"));
    QVERIFY(
        QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/sample.jpg"), path));
    QVERIFY(QFile(path).setPermissions(QFile::ReadOwner | QFile::WriteOwner));
    owl::library::post::PostInfo info;
    info.tags = {{QStringLiteral("creator"), QStringLiteral("fulano")},
                 {QString(), QStringLiteral("blue_eyes")}};
    QVERIFY(owl::library::post::writeTags(path, info));
    QTemporaryDir data;
    owl::library::database::MediaDb db(
        data.filePath(QStringLiteral("media.db")));
    owl::library::database::MediaIndex index({dir.path()});
    index.setTagReader(&owl::library::database::readFileTags);
    QSignalSpy ended(&index,
                     &owl::library::database::MediaIndex::tagsPassEnded);
    index.rescan();
    QTRY_COMPARE(ended.count(), 1);
    QCOMPARE(ended.at(0).at(0).toInt(), 1);
    const QString kept = QFileInfo(dir.path()).absoluteFilePath() +
                         QStringLiteral("/tagged.jpg");
    QCOMPARE(searchFinds(db, QStringLiteral("blue_eyes")), QStringList({kept}));
    QCOMPARE(searchFinds(db, QStringLiteral("creator:fulano")),
             QStringList({kept}));
    QCOMPARE(db.tagsReadAt(kept),
             std::optional<qint64>(
                 QFileInfo(kept).lastModified().toMSecsSinceEpoch()));
  }

  // A file read once isn't read again until it changes.
  void skipsUnchangedFiles() {
    QTemporaryDir dir;
    const QDateTime today = now();
    for (const char* name : {"a.mp4", "b.jpg", "c.png"}) {
      writeFile(dir.filePath(QLatin1String(name)), today.addSecs(-60));
    }
    QTemporaryDir data;
    owl::library::database::MediaDb db(
        data.filePath(QStringLiteral("media.db")));
    owl::library::database::MediaIndex index({dir.path()});
    index.setTagReader(&countingReader);
    g_reads = 0;
    QSignalSpy ended(&index,
                     &owl::library::database::MediaIndex::tagsPassEnded);
    index.rescan();
    QTRY_COMPARE(ended.count(), 1);
    QCOMPARE(ended.at(0).at(0).toInt(), 3);
    QCOMPARE(g_reads.load(), 3);
    QCOMPARE(searchFinds(db, QStringLiteral("counted")).size(), 3);
    index.rescan();
    QTRY_COMPARE(ended.count(), 2);
    QCOMPARE(ended.at(1).at(0).toInt(), 0);
    QCOMPARE(g_reads.load(), 3);
    // One changed: read again, alone.
    writeFile(dir.filePath(QStringLiteral("b.jpg")), today);
    index.rescan();
    QTRY_COMPARE(ended.count(), 3);
    QCOMPARE(ended.at(2).at(0).toInt(), 1);
    QCOMPARE(g_reads.load(), 4);
  }

  // Review focus 5: the first reading stopped in the middle (the app left
  // the screen) goes on at the next walk, without reading again what it
  // read.
  void importResumesWhereItStopped() {
    QTemporaryDir dir;
    const QDateTime today = now();
    const int files = owl::library::database::MediaIndex::kTagBatch + 10;
    for (int i = 0; i < files; ++i) {
      writeFile(dir.filePath(QStringLiteral("%1.jpg").arg(i)),
                today.addSecs(-i));
    }
    QTemporaryDir data;
    owl::library::database::MediaDb db(
        data.filePath(QStringLiteral("media.db")));
    owl::library::database::MediaIndex index({dir.path()});
    index.setTagReader(&countingReader);
    g_reads = 0;
    // Off the screen as the first batch is kept: on the walking thread,
    // between batches, as the app's state would.
    const QMetaObject::Connection leave = connect(
        &index, &owl::library::database::MediaIndex::tagsImported, &index,
        [&index] { index.setOnScreen(false); }, Qt::DirectConnection);
    QSignalSpy ended(&index,
                     &owl::library::database::MediaIndex::tagsPassEnded);
    index.rescan();
    QTRY_COMPARE(ended.count(), 1);
    QCOMPARE(ended.at(0).at(0).toInt(),
             owl::library::database::MediaIndex::kTagBatch);
    QCOMPARE(searchFinds(db, QStringLiteral("counted")).size(),
             owl::library::database::MediaIndex::kTagBatch);
    disconnect(leave);
    // Off the screen still: the next walk reads nothing.
    index.rescan();
    QTRY_COMPARE(ended.count(), 2);
    QCOMPARE(ended.at(1).at(0).toInt(), 0);
    // Back on it: only the ten left.
    index.setOnScreen(true);
    index.rescan();
    QTRY_COMPARE(ended.count(), 3);
    QCOMPARE(ended.at(2).at(0).toInt(), 10);
    QCOMPARE(g_reads.load(), files);
    QCOMPARE(searchFinds(db, QStringLiteral("counted")).size(), files);
  }

  void skipsHiddenFoldersAndDepthPastThree() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QDateTime today = now();
    // Newest first: top, c, e.
    writeFile(dir.filePath(QStringLiteral("top.mp4")), today);
    writeFile(dir.filePath(QStringLiteral(".hidden.mp4")), today);
    writeFile(dir.filePath(QStringLiteral(".x/a.mp4")), today);
    // Depth 4, then the deepest found (3).
    writeFile(dir.filePath(QStringLiteral("1/2/3/4/b.mp4")), today);
    writeFile(dir.filePath(QStringLiteral("1/2/3/c.mp4")), today.addSecs(-1));
    // Apps' data, under the root only.
    writeFile(dir.filePath(QStringLiteral("Android/d.mp4")), today);
    writeFile(dir.filePath(QStringLiteral("1/Android/e.mp4")),
              today.addSecs(-2));
    // A folder link: its files would come twice (loop/2/3/c.mp4).
    QVERIFY(QFile::link(dir.filePath(QStringLiteral("1")),
                        dir.filePath(QStringLiteral("loop"))));

    owl::library::database::MediaIndex index({dir.path()});
    QSignalSpy changed(&index, &owl::library::database::MediaIndex::changed);
    index.rescan();
    QTRY_COMPARE(changed.count(), 1);
    QCOMPARE(namesOf(index.media()),
             QStringList({QStringLiteral("top.mp4"), QStringLiteral("c.mp4"),
                          QStringLiteral("e.mp4")}));
    QCOMPARE(
        index.media().at(1).folder,
        QFileInfo(dir.path()).absoluteFilePath() + QStringLiteral("/1/2/3"));
  }

  void missingRootIsEmptyNotAnError() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    owl::library::database::MediaIndex index(
        {dir.filePath(QStringLiteral("missing"))});
    QSignalSpy changed(&index, &owl::library::database::MediaIndex::changed);
    index.rescan();
    QTRY_COMPARE(changed.count(), 1);
    // Once: no second word after it.
    QTest::qWait(100);
    QCOMPARE(changed.count(), 1);
    QVERIFY(index.media().isEmpty());
    QVERIFY(!index.scanning());
  }

  void rescanDoesNotBlockTheCaller() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QDateTime today = now();
    for (int folder = 0; folder < 20; ++folder) {
      for (int file = 0; file < 100; ++file) {
        writeFile(
            dir.filePath(QStringLiteral("f%1/v%2.mp4").arg(folder).arg(file)),
            today.addDays(-1));
      }
    }

    owl::library::database::MediaIndex index({dir.path()});
    QSignalSpy changed(&index, &owl::library::database::MediaIndex::changed);
    QList<QThread*> threads;
    // Direct: the thread that emits, not the receiver's.
    connect(
        &index, &owl::library::database::MediaIndex::changed, this,
        [&threads] { threads.append(QThread::currentThread()); },
        Qt::DirectConnection);
    QElapsedTimer timer;
    timer.start();
    index.rescan();
    QVERIFY2(timer.elapsed() < 50, "rescan() walked the folders itself");
    // 2000 files may be walked in under 50 ms: the walk being elsewhere is
    // what tells.
    QVERIFY(index.scanning());
    QCOMPARE(changed.count(), 0);

    // Asked during the first walk, or before it began: it runs after.
    writeFile(dir.filePath(QStringLiteral("late.mp4")), today);
    index.rescan();
    QTRY_VERIFY_WITH_TIMEOUT(!index.scanning(), 20000);
    const QList<owl::library::database::IndexedMedia> media = index.media();
    QCOMPARE(media.size(), 2001);
    QCOMPARE(media.first().name, QStringLiteral("late.mp4"));
    QVERIFY(changed.count() >= 1);
    QVERIFY(std::ranges::all_of(
        threads, [this](QThread* thread) { return thread == this->thread(); }));

    // Gone mid-walk: it stops and joins its thread.
    {
      owl::library::database::MediaIndex busy({dir.path()});
      busy.rescan();
    }
  }

  void rootsAreTheStoragesMediaFolders() {
    QCOMPARE(owl::library::database::MediaIndex::rootsIn(
                 QStringLiteral("/storage/emulated/0")),
             QStringList({QStringLiteral("/storage/emulated/0/Movies"),
                          QStringLiteral("/storage/emulated/0/Download"),
                          QStringLiteral("/storage/emulated/0/DCIM"),
                          QStringLiteral("/storage/emulated/0/Pictures"),
                          QStringLiteral("/storage/emulated/0/Music")}));
  }
};

QTEST_MAIN(TestMediaIndex)
#include "tst_mediaindex.moc"

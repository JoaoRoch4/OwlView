// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTime>
#include <QUrl>

#include "devicelist.h"
#include "mediaindex.h"

namespace {

QDateTime day(int n) { return {QDate(2026, 11, n), QTime(12, 0)}; }

// A file at path (its folders made), modified at modified.
void writeFile(const QString& path, const QDateTime& modified) {
  QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  QCOMPARE(file.write(QByteArray(1, 'x')), 1);
  // Written before the time is set, or the write would set it again.
  QVERIFY(file.flush());
  QVERIFY(file.setFileTime(modified, QFileDevice::FileModificationTime));
}

// A folder of media, walked once before the test looks.
struct Fixture {
  QTemporaryDir dir;
  owl::library::database::MediaIndex index{{dir.path()}};

  QString path(const char* name) const {
    return QFileInfo(dir.path()).absoluteFilePath() + QLatin1Char('/') +
           QLatin1String(name);
  }
  QUrl url(const char* name) const { return QUrl::fromLocalFile(path(name)); }

  void walk() {
    index.rescan();
    QTRY_VERIFY(!index.scanning());
  }
};

}  // namespace

// The device's videos as a list of the drawer (the user's request of
// 2026-11-16): what MediaIndex finds, videos only, newest first.
class TestDeviceList : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // The videos and, since 2026-12-18, the pictures (the user: "faz as fotos
  // também aparecerem na playlist dispositivo"); never the songs.
  void holdsTheVideosAndPicturesNewestFirst() {
    Fixture f;
    writeFile(f.path("old.mp4"), day(1));
    writeFile(f.path("new.mkv"), day(3));
    writeFile(f.path("song.mp3"), day(4));
    writeFile(f.path("photo.jpg"), day(5));
    f.walk();
    owl::library::database::DeviceList list;
    list.setIndex(&f.index);
    QCOMPARE(list.count(), 3);
    QCOMPARE(list.source(0), f.url("photo.jpg"));
    QCOMPARE(list.source(1), f.url("new.mkv"));
    QCOMPARE(list.source(2), f.url("old.mp4"));
    QCOMPARE(list.name(0), QStringLiteral("photo.jpg"));
    QCOMPARE(list.indexOf(f.url("song.mp3")), -1);
    QCOMPARE(list.title(), QStringLiteral("Device"));
    // What the drawer offers: none of sorting, clearing, adding, removing.
    QVERIFY(!list.reorderable());
    QVERIFY(!list.clearable());
    QVERIFY(!list.addable());
    QVERIFY(!list.removable());
  }

  // A walk later (a video saved meanwhile): the list follows it.
  void followsTheIndex() {
    Fixture f;
    writeFile(f.path("a.mp4"), day(1));
    f.walk();
    owl::library::database::DeviceList list;
    list.setIndex(&f.index);
    QCOMPARE(list.count(), 1);
    writeFile(f.path("b.mp4"), day(2));
    f.walk();
    QTRY_COMPARE(list.count(), 2);
    QCOMPARE(list.source(0), f.url("b.mp4"));
  }

  // Every return to the Home walks the folders: the same videos keep their
  // rows (a reset made every row again on the GUI thread, and the drawer's
  // list lost its place).
  void aWalkThatFindsTheSameVideosKeepsTheRows() {
    Fixture f;
    writeFile(f.path("a.mp4"), day(1));
    writeFile(f.path("b.mp4"), day(2));
    f.walk();
    owl::library::database::DeviceList list;
    list.setIndex(&f.index);
    QSignalSpy walked(&f.index, &owl::library::database::MediaIndex::changed);
    QSignalSpy reset(&list, &QAbstractItemModel::modelReset);
    f.walk();
    QTRY_COMPARE(walked.count(), 1);
    QCOMPARE(reset.count(), 0);
    QCOMPARE(list.count(), 2);
    QCOMPARE(list.source(0), f.url("b.mp4"));
  }

  // A file renamed or gone (FileActions, through MediaLists): at once.
  void renamesAndRemovals() {
    Fixture f;
    writeFile(f.path("a.mp4"), day(1));
    writeFile(f.path("b.mp4"), day(2));
    f.walk();
    owl::library::database::DeviceList list;
    list.setIndex(&f.index);
    QCOMPARE(list.relocate(f.url("a.mp4"), f.url("c.mp4")), 1);
    QCOMPARE(list.indexOf(f.url("c.mp4")), 1);
    list.removeAt(f.url("b.mp4"));
    QCOMPARE(list.count(), 1);
    // Its own remove, clear and move do nothing.
    list.remove(0);
    list.clear();
    QCOMPARE(list.count(), 1);
  }
};

QTEST_MAIN(TestDeviceList)
#include "tst_devicelist.moc"

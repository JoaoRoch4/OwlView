// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "documents.h"
#include "filebrowser.h"
#include "mediadb.h"
#include "volumes.h"

namespace {

// The names of the browser's rows, in order.
QStringList namesOf(const owl::storage::FileBrowser& browser) {
  QStringList names;
  for (int row = 0; row < browser.rowCount({}); ++row) {
    names.append(
        browser.data(browser.index(row), owl::storage::FileBrowser::kNameRole)
            .toString());
  }
  return names;
}

}  // namespace

// The in-app file browser, the real one (on the desktop it lists with
// QDirListing): its search by the name and by tags.
class TestFileBrowser : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // A plain copy, byte for byte (documents::copyFile, the paste between a
  // tree and the storage).
  void copyFileCopies() {
    QTemporaryDir dir;
    const QString from = dir.filePath(QStringLiteral("small.txt"));
    const QByteArray bytes("a few bytes");
    {
      QFile file(from);
      QVERIFY(file.open(QIODevice::WriteOnly));
      QCOMPARE(file.write(bytes), bytes.size());
    }
    const QString to = dir.filePath(QStringLiteral("copy.txt"));
    QVERIFY(owl::storage::documents::copyFile(QUrl::fromLocalFile(from),
                                              QUrl::fromLocalFile(to)));
    QFile copy(to);
    QVERIFY(copy.open(QIODevice::ReadOnly));
    QCOMPARE(copy.readAll(), bytes);
  }

  // A copy is true only once its bytes reached the file: a cut deletes the
  // source on true. /dev/full fails every write, like a full disk, and a
  // small file stays in QFile's buffer until the flush, so before the fix
  // the copy said true.
  void copyFileFailsOnAFullDisk() {
    const QString full = QStringLiteral("/dev/full");
    if (!QFile::exists(full)) QSKIP("This system has no /dev/full.");
    QTemporaryDir dir;
    const QString from = dir.filePath(QStringLiteral("small.txt"));
    {
      QFile file(from);
      QVERIFY(file.open(QIODevice::WriteOnly));
      QVERIFY(file.write("a few bytes") > 0);
    }
    QVERIFY(!owl::storage::documents::copyFile(QUrl::fromLocalFile(from),
                                               QUrl::fromLocalFile(full)));
  }

  // The search by tags (2026-12-08): a tag of the folder's files finds
  // them, the name still counts, and plain text stays by the name.
  void browserFiltersByTag() {
    QTemporaryDir data;
    owl::library::database::MediaDb db(
        data.filePath(QStringLiteral("media.db")));
    QTemporaryDir media;
    const QString folder = QDir::cleanPath(media.path());
    for (const char* name : {"a.mp4", "b.mp4", "blonde_c.mp4"}) {
      QFile file(folder + QLatin1Char('/') + QLatin1String(name));
      QVERIFY(file.open(QIODevice::WriteOnly));
      file.write("x");
    }
    QVERIFY(db.putFileTags(folder + QStringLiteral("/a.mp4"), 1,
                           {{QString(), QStringLiteral("blonde")}}));
    owl::storage::FileBrowser browser;
    browser.openFolderUrl(QUrl::fromLocalFile(folder));
    QTRY_COMPARE(browser.rowCount({}), 3);
    browser.setSearch(QStringLiteral("blonde"));
    QTRY_COMPARE(
        namesOf(browser),
        QStringList({QStringLiteral("a.mp4"), QStringLiteral("blonde_c.mp4")}));
    // A `-` hides by the tag and by the name too (the user, 2026-12-18:
    // "o - deve ocultar tudo").
    browser.setSearch(QStringLiteral("-blonde"));
    QTRY_COMPARE(namesOf(browser), QStringList({QStringLiteral("b.mp4")}));
    browser.setSearch(QStringLiteral("b."));
    QCOMPARE(namesOf(browser), QStringList({QStringLiteral("b.mp4")}));
  }

  // ExternalVolumes.kt's text: a path's line, then its name's.
  void volumesAreRead() {
    using owl::storage::volumes::Volume;
    QCOMPARE(owl::storage::volumes::parse(QString()), QList<Volume>());
    const QList<Volume> two = owl::storage::volumes::parse(QStringLiteral(
        "/storage/1234-ABCD\nSD card\n/mnt/media_rw/5678-EF01\n"));
    QCOMPARE(two.size(), qsizetype{2});
    QCOMPARE(two.at(0).name, QStringLiteral("SD card"));
    QCOMPARE(two.at(0).path, QStringLiteral("/storage/1234-ABCD"));
    // Without a name it goes by its id.
    QCOMPARE(two.at(1).name, QStringLiteral("5678-EF01"));
  }

  // A drive plugged in is a place after the storage, with nothing above
  // it; when it goes, the browser goes back to the storage.
  void aDriveIsAPlace() {
    QTemporaryDir drive;
    const QString root = QDir::cleanPath(drive.path());
    QVERIFY(QDir(root).mkdir(QStringLiteral("Trip")));
    owl::storage::FileBrowser browser;
    const qsizetype before = browser.places().size();
    QSignalSpy places(&browser, &owl::storage::FileBrowser::placesChanged);
    browser.setVolumes({{QStringLiteral("USB drive"), root}});
    QCOMPARE(places.count(), 1);
    QCOMPARE(browser.places().size(), before + 1);
    QCOMPARE(browser.places().at(1).name, QStringLiteral("USB drive"));
    browser.openPlace(1);
    QCOMPARE(browser.place(), 1);
    QCOMPARE(browser.folderName(), QStringLiteral("USB drive"));
    QVERIFY(browser.hasAccess());
    QVERIFY(!browser.canGoUp());
    QTRY_COMPARE(namesOf(browser), QStringList({QStringLiteral("Trip")}));
    browser.openFolderUrl(QUrl::fromLocalFile(root + QStringLiteral("/Trip")));
    QCOMPARE(browser.place(), 1);
    QVERIFY(browser.canGoUp());
    browser.setVolumes({});
    QCOMPARE(browser.places().size(), before);
    QCOMPARE(browser.folderUrl(),
             QUrl::fromLocalFile(owl::storage::FileBrowser::storagePath()));
  }

  // The last run's folder on a drive, found again before the drives are
  // known: its name and what is above it follow once they are.
  void aSavedFolderBecomesADrive() {
    QTemporaryDir drive;
    const QString root = QDir::cleanPath(drive.path());
    owl::storage::FileBrowser browser;
    browser.openFolderUrl(QUrl::fromLocalFile(root));
    QVERIFY(browser.canGoUp());
    QSignalSpy folder(&browser, &owl::storage::FileBrowser::folderChanged);
    browser.setVolumes({{QStringLiteral("USB drive"), root}});
    QCOMPARE(folder.count(), 1);
    QCOMPARE(browser.folderName(), QStringLiteral("USB drive"));
    QVERIFY(!browser.canGoUp());
  }

  // Android opens a USB drive only to a process that started with the
  // access: its place says so instead of showing an empty folder.
  void aClosedDriveNeedsARestart() {
    QTemporaryDir drive;
    const QString root = QDir::cleanPath(drive.path());
    QVERIFY(QFile::setPermissions(root, {}));
    if (QFileInfo(root).isReadable()) QSKIP("root reads any folder.");
    owl::storage::FileBrowser browser;
    const QList<owl::storage::volumes::Volume> volumes{
        {QStringLiteral("USB drive"), root}};
    browser.setVolumes(volumes);
    browser.openPlace(1);
    QCOMPARE(browser.folderName(), QStringLiteral("USB drive"));
    QVERIFY(!browser.hasAccess());
    QVERIFY(browser.needsRestart());
    QVERIFY(!browser.driveRefused());  // The restart is still to try.
    QVERIFY(QFile::setPermissions(
        root, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    browser.setVolumes(volumes);  // Read again: now it opens.
    QVERIFY(browser.hasAccess());
    QVERIFY(!browser.needsRestart());
  }
};

QTEST_GUILESS_MAIN(TestFileBrowser)
#include "tst_filebrowser.moc"

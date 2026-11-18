// SPDX-License-Identifier: BSD-3-Clause

#include <signal.h>

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <memory>
#include <utility>

#include "downloadmanager.h"
#include "fakeytdlp.h"
#include "filebrowser.h"

namespace {

int statusAt(const DownloadManager& downloads, int row) {
  return downloads.data(downloads.index(row), DownloadManager::kStatusRole)
      .toInt();
}

QString detailAt(const DownloadManager& downloads, int row) {
  return downloads.data(downloads.index(row), DownloadManager::kDetailRole)
      .toString();
}

QString fileAt(const DownloadManager& downloads, int row) {
  return downloads.data(downloads.index(row), DownloadManager::kFileRole)
      .toUrl()
      .toLocalFile();
}

// How many rows have status.
int countOf(const DownloadManager& downloads, DownloadManager::Status status) {
  int count = 0;
  for (int row = 0; row < downloads.rowCount({}); ++row) {
    if (statusAt(downloads, row) == status) ++count;
  }
  return count;
}

// Whether the process pid still runs.
bool alive(qint64 pid) { return ::kill(static_cast<pid_t>(pid), 0) == 0; }

// The folder a run of the fake yt-dlp was told to save in ("<pid> <temp>
// <home>").
QString homeOf(const QString& start) { return start.section(u' ', 2); }

constexpr int kTimeoutMs = 15000;

}  // namespace

class TestDownloadManager : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // Every test starts with no saved list.
  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    // The folders and quality chosen in an earlier test.
    QSettings().remove(QStringLiteral("downloads"));
  }

  // The ↺ of a download cancelled (or failed): queued again, the same page.
  void retryQueuesACancelledOneAgain() {
    DownloadManager downloads;
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    downloads.cancel(0);
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(DownloadManager::Cancelled));
    QVERIFY(downloads.canRetry(0));
    downloads.retry(0);
    const int status = statusAt(downloads, 0);
    QVERIFY2(
        status == DownloadManager::Queued || status == DownloadManager::Running,
        qPrintable(QString::number(status)));
    QCOMPARE(downloads.rowCount({}), 1);  // The same entry, not a new one.
    QVERIFY(!downloads.canRetry(0));
    downloads.cancel(0);
  }

  // Nothing to retry in one waiting, running or saved, nor out of range.
  void retryLeavesTheOthers() {
    DownloadManager downloads;
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QVERIFY(!downloads.canRetry(0));
    downloads.retry(0);
    downloads.retry(7);
    downloads.retry(-1);
    QCOMPARE(downloads.rowCount({}), 1);
    QVERIFY(!downloads.canRetry(7));
    downloads.cancel(0);
  }

  // A link downloaded goes into the online list too (Main.qml passes it on).
  void aDownloadTellsItsLink() {
    DownloadManager downloads;
    QSignalSpy added(&downloads, &DownloadManager::linkAdded);
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QCOMPARE(added.count(), 1);
    QCOMPARE(added.at(0).at(0).toUrl(),
             QUrl(QStringLiteral("https://x.test/v")));
    QVERIFY(!downloads.download(QStringLiteral("not a link")));
    QCOMPARE(added.count(), 1);
    downloads.cancel(0);
  }

  // The context menu's "Copy link": the page each entry downloads.
  void eachEntryTellsItsPage() {
    DownloadManager downloads;
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QCOMPARE(downloads.linkAt(0), QStringLiteral("https://x.test/v"));
    QCOMPARE(downloads.linkAt(3), QString());
    downloads.cancel(0);
  }

  // Movies and Pictures of the phone's storage, until others are chosen.
  void theFoldersDefaultToMoviesAndPictures() {
    DownloadManager downloads;
    QCOMPARE(downloads.folderOf(DownloadManager::Videos),
             FileBrowser::storagePath() + QStringLiteral("/Movies"));
    QCOMPARE(downloads.folderOf(DownloadManager::Pictures),
             FileBrowser::storagePath() + QStringLiteral("/Pictures"));
    QCOMPARE(downloads.property("videoFolderName").toString(),
             QStringLiteral("Movies"));
    QCOMPARE(downloads.property("pictureFolderName").toString(),
             QStringLiteral("Pictures"));
  }

  // A page (yt-dlp's) is saved in the videos' folder.
  void aPageIsSavedInTheVideoFolder() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    QTemporaryDir dir;
    const QString videos = dir.filePath(QStringLiteral("V"));
    QVERIFY(QDir().mkpath(videos));
    DownloadManager downloads;
    downloads.setFolder(DownloadManager::Videos, videos);
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QTRY_COMPARE_WITH_TIMEOUT(statusAt(downloads, 0),
                              static_cast<int>(DownloadManager::Done),
                              kTimeoutMs);
    QCOMPARE(ytdlp.starts().size(), 1);
    QCOMPARE(homeOf(ytdlp.starts().at(0)), videos);
    QCOMPARE(QFileInfo(fileAt(downloads, 0)).absolutePath(), videos);
  }

  // Kept for the next run; empty goes back to the default.
  void aFolderSetIsKept() {
    QTemporaryDir dir;
    const QString pictures = dir.filePath(QStringLiteral("P"));
    {
      DownloadManager downloads;
      QSignalSpy changed(&downloads, &DownloadManager::foldersChanged);
      downloads.setFolder(DownloadManager::Pictures, pictures);
      QCOMPARE(changed.count(), 1);
      downloads.setFolder(DownloadManager::Pictures, pictures);  // The same.
      QCOMPARE(changed.count(), 1);
    }
    DownloadManager downloads;
    QCOMPARE(downloads.folderOf(DownloadManager::Pictures), pictures);
    QSignalSpy changed(&downloads, &DownloadManager::foldersChanged);
    downloads.setFolder(DownloadManager::Pictures, QString());
    QCOMPARE(changed.count(), 1);
    QCOMPARE(downloads.folderOf(DownloadManager::Pictures),
             FileBrowser::storagePath() + QStringLiteral("/Pictures"));
  }

  // A chosen folder gone: the download fails saying so, and no yt-dlp runs.
  void aMissingFolderFails() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    QTemporaryDir dir;
    const QString gone = dir.filePath(QStringLiteral("gone"));
    DownloadManager downloads;
    downloads.setFolder(DownloadManager::Videos, gone);
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QTRY_COMPARE_WITH_TIMEOUT(statusAt(downloads, 0),
                              static_cast<int>(DownloadManager::Failed),
                              kTimeoutMs);
    QVERIFY2(detailAt(downloads, 0).contains(gone),
             qPrintable(detailAt(downloads, 0)));
    QVERIFY(ytdlp.starts().isEmpty());
  }

  // Up to 4 at once; the fifth waits its turn, the oldest first.
  void fourRunAtOnce() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DownloadManager downloads;
    downloads.setFolder(DownloadManager::Videos, dir.path());
    for (int i = 0; i < 5; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DownloadManager::Running), 4,
                              kTimeoutMs);
    QCOMPARE(countOf(downloads, DownloadManager::Queued), 1);
    // Newest first on screen: the last row is the first one asked for.
    QCOMPARE(statusAt(downloads, 4),
             static_cast<int>(DownloadManager::Running));
    QCOMPARE(statusAt(downloads, 0), static_cast<int>(DownloadManager::Queued));
    QCOMPARE(downloads.property("maxRunning").toInt(), 4);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DownloadManager::Done), 5,
                              kTimeoutMs);
    QVERIFY(!ytdlp.overlapped());
  }

  // Closing the app stops every run at once.
  void quittingStopsEveryRun() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    auto downloads = std::make_unique<DownloadManager>();
    downloads->setFolder(DownloadManager::Videos, dir.path());
    for (int i = 0; i < 4; ++i) {
      QVERIFY(downloads->download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 4, kTimeoutMs);
    QList<qint64> pids;
    for (const QString& start : ytdlp.starts()) {
      pids.append(start.section(u' ', 0, 0).toLongLong());
    }
    QElapsedTimer clock;
    clock.start();
    downloads.reset();
    QVERIFY2(clock.elapsed() < 5000,
             qPrintable(QString::number(clock.elapsed())));
    for (const qint64 pid : std::as_const(pids)) {
      QTRY_VERIFY2_WITH_TIMEOUT(!alive(pid), qPrintable(QString::number(pid)),
                                kTimeoutMs);
    }
  }
};

QTEST_MAIN(TestDownloadManager)
#include "tst_downloadmanager.moc"

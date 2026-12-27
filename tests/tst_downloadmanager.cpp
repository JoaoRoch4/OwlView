// SPDX-License-Identifier: BSD-3-Clause

#include <owl/async/process.h>
#include <signal.h>
#include <sys/resource.h>

#include <QBuffer>
#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFileInfoList>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <algorithm>
#include <atomic>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "applog.h"
#include "boardlogins.h"
#include "downloadmanager.h"
#include "fakeytdlp.h"
#include "filebrowser.h"
#include "freememory.h"
#include "httpstub.h"
#include "mediadb.h"
#include "posttags.h"
#include "priorityrule.h"
#include "searchquery.h"
#include "tagapi.h"
#include "ytdlp.h"

namespace {

int statusAt(const owl::jobs::DownloadManager& downloads, int row) {
  return downloads
      .data(downloads.index(row), owl::jobs::DownloadManager::kStatusRole)
      .toInt();
}

QString detailAt(const owl::jobs::DownloadManager& downloads, int row) {
  return downloads
      .data(downloads.index(row), owl::jobs::DownloadManager::kDetailRole)
      .toString();
}

QString fileAt(const owl::jobs::DownloadManager& downloads, int row) {
  return downloads
      .data(downloads.index(row), owl::jobs::DownloadManager::kFileRole)
      .toUrl()
      .toLocalFile();
}

// How many rows have status.
int countOf(const owl::jobs::DownloadManager& downloads,
            owl::jobs::DownloadManager::Status status) {
  int count = 0;
  for (int row = 0; row < downloads.rowCount({}); ++row) {
    if (statusAt(downloads, row) == status) ++count;
  }
  return count;
}

// Whether the process pid still runs.
bool alive(qint64 pid) { return ::kill(static_cast<pid_t>(pid), 0) == 0; }

// 64 KiB that differ along their length.
QByteArray body() {
  QByteArray bytes(64 * 1024, Qt::Uninitialized);
  for (qsizetype i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<char>(i % 251);
  }
  return bytes;
}

QByteArray contents(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// The size of the .part files in a work folder.
qint64 partSize(const QString& work) {
  qint64 size = 0;
  for (const QFileInfo& part :
       QDir(work).entryInfoList({QStringLiteral("*.part")}, QDir::Files)) {
    size += part.size();
  }
  return size;
}

// The folder a run of the fake yt-dlp was told to save in ("<pid> <temp>
// <home>").
QString homeOf(const QString& start) { return start.section(u' ', 2); }

constexpr int kTimeoutMs = 15000;

// The post's tags as the script sends them (namespaced already).
owl::library::post::PostInfo boardPost(bool with_tags) {
  owl::library::post::PostInfo info;
  info.site = QStringLiteral("rule34");
  info.id = QStringLiteral("1");
  info.post = QUrl(
      QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1"));
  info.md5 = QStringLiteral("0123456789abcdef0123456789abcdef");
  if (with_tags) {
    info.tags = {{QStringLiteral("creator"), QStringLiteral("someone")},
                 {QString(), QStringLiteral("landscape")},
                 {QStringLiteral("rating"), QStringLiteral("safe")}};
  }
  return info;
}

// The paths the search finds for query, as the Home's search asks.
QStringList searchFinds(const owl::library::database::MediaDb& db,
                        const QString& query) {
  QStringList paths;
  for (const owl::library::database::MediaDb::Candidate& medium : db.candidates(
           owl::library::search::SearchQuery::parse(query), {}, 500)) {
    paths.append(medium.path);
  }
  return paths;
}

constexpr qint64 kMiB = qint64{1} << 20;
// Android's memory for the rush mode: plenty free above its threshold.
owl::core::MemoryNow plentyFree() {
  return {.available = 4096 * kMiB, .threshold = 512 * kMiB};
}
// One yt-dlp of bytes, as owl::async::processes() tells it.
std::vector<owl::async::process_info> ytDlpWeighing(qint64 bytes) {
  owl::async::process_info python;
  python.name = "yt-dlp";
  python.memory_bytes = bytes;
  return {python};
}
// The rows with status.
QList<int> rowsWith(const owl::jobs::DownloadManager& downloads,
                    owl::jobs::DownloadManager::Status status) {
  QList<int> rows;
  for (int row = 0; row < downloads.rowCount({}); ++row) {
    if (statusAt(downloads, row) == status) rows.append(row);
  }
  return rows;
}
void useFakeGalleryDl(const char* mode) {
  qputenv("MEDIAPLAYER_GALLERYDL",
          QByteArray(TESTS_DATA_DIR "/gallerydl/fake-gallery-dl.py"));
  qputenv("FAKE_MODE", mode);
}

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
    // The fake gallery-dl's file and md5 of an earlier test.
    qunsetenv("FAKE_FILE_URL");
    qunsetenv("FAKE_MD5");
  }

  // The ↺ of a download cancelled (or failed): queued again, the same page.
  // gallery-dl prepares yt-dlp's Python with no status to report
  // (prepare({})): an empty handler must never be called. On Android that
  // threw std::bad_function_call on a download thread and ended the app at
  // every start while the job stayed queued (2026-12-08). The host has no
  // Android branch to run; this keeps the contract.
  void prepareTakesAnEmptyStatus() {
    QVERIFY(owl::connection::web::ytdlp::prepare({}).isEmpty());
  }

  void retryQueuesACancelledOneAgain() {
    owl::jobs::DownloadManager downloads;
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    downloads.cancel(0);
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Cancelled));
    QVERIFY(downloads.canRetry(0));
    downloads.retry(0);
    const int status = statusAt(downloads, 0);
    QVERIFY2(status == owl::jobs::DownloadManager::Queued ||
                 status == owl::jobs::DownloadManager::Running,
             qPrintable(QString::number(status)));
    QCOMPARE(downloads.rowCount({}), 1);  // The same entry, not a new one.
    QVERIFY(!downloads.canRetry(0));
    downloads.cancel(0);
  }

  // Nothing to retry in one waiting, running or saved, nor out of range.
  void retryLeavesTheOthers() {
    owl::jobs::DownloadManager downloads;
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
    owl::jobs::DownloadManager downloads;
    QSignalSpy added(&downloads, &owl::jobs::DownloadManager::linkAdded);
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
    owl::jobs::DownloadManager downloads;
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QCOMPARE(downloads.linkAt(0), QStringLiteral("https://x.test/v"));
    QCOMPARE(downloads.linkAt(3), QString());
    downloads.cancel(0);
  }

  // Movies and Pictures of the phone's storage, until others are chosen.
  void theFoldersDefaultToMoviesAndPictures() {
    owl::jobs::DownloadManager downloads;
    QCOMPARE(
        downloads.folderOf(owl::jobs::DownloadManager::Videos),
        owl::storage::FileBrowser::storagePath() + QStringLiteral("/Movies"));
    QCOMPARE(
        downloads.folderOf(owl::jobs::DownloadManager::Pictures),
        owl::storage::FileBrowser::storagePath() + QStringLiteral("/Pictures"));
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
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, videos);
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(ytdlp.starts().size(), 1);
    QCOMPARE(homeOf(ytdlp.starts().at(0)), videos);
    QCOMPARE(QFileInfo(fileAt(downloads, 0)).absolutePath(), videos);
  }

  // Kept for the next run; empty goes back to the default.
  void aFolderSetIsKept() {
    QTemporaryDir dir;
    const QString pictures = dir.filePath(QStringLiteral("P"));
    {
      owl::jobs::DownloadManager downloads;
      QSignalSpy changed(&downloads,
                         &owl::jobs::DownloadManager::foldersChanged);
      downloads.setFolder(owl::jobs::DownloadManager::Pictures, pictures);
      QCOMPARE(changed.count(), 1);
      downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                          pictures);  // The same.
      QCOMPARE(changed.count(), 1);
    }
    owl::jobs::DownloadManager downloads;
    QCOMPARE(downloads.folderOf(owl::jobs::DownloadManager::Pictures),
             pictures);
    QSignalSpy changed(&downloads, &owl::jobs::DownloadManager::foldersChanged);
    downloads.setFolder(owl::jobs::DownloadManager::Pictures, QString());
    QCOMPARE(changed.count(), 1);
    QCOMPARE(
        downloads.folderOf(owl::jobs::DownloadManager::Pictures),
        owl::storage::FileBrowser::storagePath() + QStringLiteral("/Pictures"));
  }

  // A chosen folder gone: the download fails saying so, and no yt-dlp runs.
  void aMissingFolderFails() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    QTemporaryDir dir;
    const QString gone = dir.filePath(QStringLiteral("gone"));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, gone);
    QSignalSpy lost(&downloads, &owl::jobs::DownloadManager::lost);
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Failed), kTimeoutMs);
    QVERIFY2(detailAt(downloads, 0).contains(gone),
             qPrintable(detailAt(downloads, 0)));
    QTRY_COMPARE(lost.count(), 1);
    QVERIFY(ytdlp.starts().isEmpty());
  }

  // A YouTube Music album: a download a song, by its name, the first of the
  // list the first to come; the album's own page is none.
  void aListIsADownloadASong() {
    FakeYtDlp ytdlp;
    ytdlp.setList(
        "{\"url\": \"https://music.youtube.com/watch?v=1\", \"title\": "
        "\"One\"}\n{\"url\": \"https://music.youtube.com/watch?v=2\", "
        "\"title\": \"Two\"}\n");
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.download(
        QStringLiteral("https://music.youtube.com/playlist?list=OLAK5uy_x")));
    QTRY_COMPARE_WITH_TIMEOUT(downloads.rowCount(QModelIndex()), 2, kTimeoutMs);
    const auto title = [&downloads](int row) {
      return downloads
          .data(downloads.index(row), owl::jobs::DownloadManager::kTitleRole)
          .toString();
    };
    QCOMPARE(title(1), QStringLiteral("One"));
    QCOMPARE(title(0), QStringLiteral("Two"));
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Done), 2, kTimeoutMs);
  }

  // One that can't be read says so, and leaves nothing behind.
  void aListThatCannotBeRead() {
    FakeYtDlp ytdlp;
    ytdlp.setList("");
    owl::jobs::DownloadManager downloads;
    QSignalSpy failed(&downloads, &owl::jobs::DownloadManager::listFailed);
    QVERIFY(downloads.download(
        QStringLiteral("https://www.youtube.com/playlist?list=PLx")));
    QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, kTimeoutMs);
    QVERIFY(!failed.first().first().toString().isEmpty());
    QCOMPARE(downloads.rowCount(QModelIndex()), 0);
  }

  // Up to 4 at once; the fifth waits its turn, the oldest first.
  // Two downloading at once (the user, 2026-12-22: "divide 2 threads para
  // download, 2 threads para identificar o arquivo ... são 4 threads para
  // download que trava o celular").
  void twoDownloadAtOnce() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    for (int i = 0; i < 5; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Running), 2, kTimeoutMs);
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Queued), 3);
    // Newest first on screen: the last row is the first one asked for.
    QCOMPARE(statusAt(downloads, 4),
             static_cast<int>(owl::jobs::DownloadManager::Running));
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Queued));
    QCOMPARE(downloads.property("maxRunning").toInt(), 2);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Done), 5, kTimeoutMs);
    QVERIFY(!ytdlp.overlapped());
  }

  // How many download at once: 2 until the user chooses (the user,
  // 2026-12-27: "coloca um combo de quantas threads pra download").
  void maxRunningDefaultsToTwo() {
    owl::jobs::DownloadManager downloads;
    QCOMPARE(downloads.property("maxRunning").toInt(), 2);
  }

  // Raised, those waiting start.
  void raiseMaxRunningStartsWaiting() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    for (int i = 0; i < 5; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Running), 2, kTimeoutMs);
    QVERIFY(downloads.setProperty("maxRunning", 4));
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Running), 4, kTimeoutMs);
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Queued), 1);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Done), 5, kTimeoutMs);
  }

  // Lowered, those running go on (none paused nor queued again); the next
  // starts only below the new limit.
  void lowerMaxRunningKeepsRunning() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.setProperty("maxRunning", 4));
    for (int i = 0; i < 6; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Running), 4, kTimeoutMs);
    QVERIFY(downloads.setProperty("maxRunning", 1));
    QTest::qWait(300);
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Running), 4);
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Queued), 2);
    // Three of the four stopped (newest first: rows 5 to 2 run): the one
    // left is the limit, and none waiting starts.
    for (const int row : {5, 4, 3}) downloads.cancel(row);
    QTest::qWait(700);
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Running), 1);
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Queued), 2);
    downloads.cancel(2);
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Running), 1, kTimeoutMs);
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Queued), 1);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Done), 2, kTimeoutMs);
  }

  // Kept for the next run of the app.
  void maxRunningIsKept() {
    {
      owl::jobs::DownloadManager downloads;
      QVERIFY(downloads.setProperty("maxRunning", 3));
    }
    const owl::jobs::DownloadManager again;
    QCOMPARE(again.property("maxRunning").toInt(), 3);
  }

  // From 1 to 6, told as it changes.
  void maxRunningIsClamped() {
    owl::jobs::DownloadManager downloads;
    QSignalSpy changed(&downloads, SIGNAL(maxRunningChanged()));
    QVERIFY(changed.isValid());
    QVERIFY(downloads.setProperty("maxRunning", 0));
    QCOMPARE(downloads.property("maxRunning").toInt(), 1);
    QVERIFY(downloads.setProperty("maxRunning", 9));
    QCOMPARE(downloads.property("maxRunning").toInt(), 6);
    QCOMPARE(changed.count(), 2);
  }

  // Prioritize downloads: the paused go too, and as many run as the memory
  // holds, up to the ceiling of 6 Pythons.
  void prioritizeResumesAndRuns() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DM downloads;
    downloads.setFolder(DM::Videos, dir.path());
    downloads.setRushSourceForTest(plentyFree,
                                   [] { return ytDlpWeighing(50 * kMiB); });
    for (int i = 0; i < 10; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 2, kTimeoutMs);
    // The newest two wait in the queue: paused.
    downloads.pause(0);
    downloads.pause(1);
    QCOMPARE(countOf(downloads, DM::Paused), 2);
    downloads.prioritize();
    QCOMPARE(downloads.rushStage(), DM::Rushing);
    QVERIFY(downloads.prioritized());
    QCOMPARE(downloads.rushTotal(), 10);
    QCOMPARE(countOf(downloads, DM::Paused), 0);
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 6, kTimeoutMs);
    QTest::qWait(1500);
    QCOMPARE(countOf(downloads, DM::Running), 6);
    QCOMPARE(countOf(downloads, DM::Queued), 4);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Done), 10, kTimeoutMs);
  }

  // A kind never measured: its first Python runs alone.
  void rushWaitsForMeasure() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DM downloads;
    downloads.setFolder(DM::Videos, dir.path());
    downloads.setRushSourceForTest(
        plentyFree, [] { return std::vector<owl::async::process_info>(); });
    for (int i = 0; i < 4; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 2, kTimeoutMs);
    downloads.pauseAll();
    QCOMPARE(countOf(downloads, DM::Paused), 4);
    downloads.prioritize();
    QCOMPARE(downloads.rushStage(), DM::Rushing);
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 1, kTimeoutMs);
    QTest::qWait(4500);  // Past kMeasuredAfter: nothing measured still.
    QCOMPARE(countOf(downloads, DM::Running), 1);
    QCOMPARE(countOf(downloads, DM::Queued), 3);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Done), 4, kTimeoutMs);
  }

  // The memory short: no more Pythons open, and none running is stopped.
  void rushStopsOpeningWithoutMemory() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DM downloads;
    downloads.setFolder(DM::Videos, dir.path());
    constexpr qint64 kThreshold = 512 * kMiB;
    // 10 MB free past the margin: less than a yt-dlp's 50.
    auto available = std::make_shared<std::atomic<qint64>>(
        kThreshold + owl::jobs::kMarginBytes + 10 * kMiB);
    downloads.setRushSourceForTest(
        [available] {
          return owl::core::MemoryNow{.available = available->load(),
                                      .threshold = kThreshold};
        },
        [] { return ytDlpWeighing(50 * kMiB); });
    for (int i = 0; i < 4; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 2, kTimeoutMs);
    downloads.prioritize();
    QCOMPARE(downloads.rushStage(), DM::Rushing);
    QTest::qWait(4500);  // Measured by then.
    QCOMPARE(countOf(downloads, DM::Running), 2);
    QCOMPARE(countOf(downloads, DM::Queued), 2);
    QCOMPARE(countOf(downloads, DM::Cancelled), 0);
    QVERIFY(downloads.freeBytes() < 50 * kMiB);
    QCOMPARE(downloads.ytDlpBytes(), 50 * kMiB);
    // The memory back: the rest open.
    available->store(plentyFree().available);
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 4, kTimeoutMs);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Done), 4, kTimeoutMs);
  }

  // Stop: those running go on; the next go by the combo's number again.
  void stopPriorityBackToCombo() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DM downloads;
    downloads.setFolder(DM::Videos, dir.path());
    downloads.setRushSourceForTest(plentyFree,
                                   [] { return ytDlpWeighing(50 * kMiB); });
    for (int i = 0; i < 10; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    downloads.prioritize();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 6, kTimeoutMs);
    downloads.stopPriority();
    QCOMPARE(downloads.rushStage(), DM::RushStopped);
    QVERIFY(!downloads.prioritized());
    QTest::qWait(500);
    QCOMPARE(countOf(downloads, DM::Running), 6);
    QCOMPARE(countOf(downloads, DM::Queued), 4);
    for (const int row : rowsWith(downloads, DM::Running))
      downloads.cancel(row);
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 2, kTimeoutMs);
    QTest::qWait(700);
    QCOMPARE(countOf(downloads, DM::Running), 2);
    QCOMPARE(countOf(downloads, DM::Queued), 2);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Done), 4, kTimeoutMs);
  }

  // The queue empty: over, every one counted.
  void rushFinishes() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DM downloads;
    downloads.setFolder(DM::Videos, dir.path());
    downloads.setRushSourceForTest(plentyFree,
                                   [] { return ytDlpWeighing(50 * kMiB); });
    for (int i = 0; i < 3; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QSignalSpy changed(&downloads, &DM::rushChanged);
    downloads.prioritize();
    QCOMPARE(downloads.rushTotal(), 3);
    QCOMPARE(downloads.rushLeftMs(), -1.0);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(downloads.rushStage(), DM::RushFinished,
                              kTimeoutMs);
    QCOMPARE(downloads.rushDone(), 3);
    QCOMPARE(downloads.rushTotal(), 3);
    QCOMPARE(downloads.rushFailed(), 0);
    QVERIFY(!changed.isEmpty());
    downloads.closeRush();
    QCOMPARE(downloads.rushStage(), DM::RushIdle);
  }

  // A site refusing too many requests: back in the queue, not failed, and
  // that site takes fewer at once.
  void refusalRequeues() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DM downloads;
    downloads.setFolder(DM::Videos, dir.path());
    downloads.setRushSourceForTest(plentyFree,
                                   [] { return ytDlpWeighing(50 * kMiB); });
    for (int i = 0; i < 4; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 2, kTimeoutMs);
    downloads.pauseAll();
    ytdlp.refuseOnce();
    downloads.prioritize();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 1, kTimeoutMs);
    QTest::qWait(4500);  // Measured: without the site's limit, all 4 would.
    QCOMPARE(countOf(downloads, DM::Failed), 0);
    QCOMPARE(countOf(downloads, DM::Running), 1);
    QCOMPARE(countOf(downloads, DM::Queued), 3);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Done), 4, kTimeoutMs);
    QCOMPARE(countOf(downloads, DM::Failed), 0);
  }

  // Paused in the mode: it stays paused, and the mode ends without it.
  void pauseDuringRushStaysPaused() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DM downloads;
    downloads.setFolder(DM::Videos, dir.path());
    downloads.setRushSourceForTest(plentyFree,
                                   [] { return ytDlpWeighing(50 * kMiB); });
    for (int i = 0; i < 3; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    downloads.prioritize();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Running), 3, kTimeoutMs);
    const int row = rowsWith(downloads, DM::Running).constFirst();
    downloads.pause(row);
    QCOMPARE(downloads.rushTotal(), 2);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(downloads.rushStage(), DM::RushFinished,
                              kTimeoutMs);
    QCOMPARE(statusAt(downloads, row), int(DM::Paused));
    QCOMPARE(countOf(downloads, DM::Done), 2);
    QCOMPARE(downloads.rushDone(), 2);
  }

  // Nothing of the mode is kept: the next run goes by the combo.
  void rushIsNotKept() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    {
      DM downloads;
      downloads.setFolder(DM::Videos, dir.path());
      downloads.setRushSourceForTest(plentyFree,
                                     [] { return ytDlpWeighing(50 * kMiB); });
      for (int i = 0; i < 4; ++i) {
        QVERIFY(
            downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
      }
      downloads.prioritize();
      QCOMPARE(downloads.rushStage(), DM::Rushing);
    }
    DM again;
    QCOMPARE(again.rushStage(), DM::RushIdle);
    QVERIFY(!again.prioritized());
    QTRY_COMPARE_WITH_TIMEOUT(countOf(again, DM::Running), 2, kTimeoutMs);
    QTest::qWait(500);
    QCOMPARE(countOf(again, DM::Running), 2);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(again, DM::Done), 4, kTimeoutMs);
  }

  // Android's limit on the service (6 hours a day): the mode stops, and
  // says why.
  void serviceTimeoutStopsRush() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DM downloads;
    downloads.setFolder(DM::Videos, dir.path());
    downloads.setRushSourceForTest(plentyFree,
                                   [] { return ytDlpWeighing(50 * kMiB); });
    for (int i = 0; i < 2; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    downloads.prioritize();
    QVERIFY(!downloads.rushTimedOut());
    DM::serviceTimedOutForTest();
    QTRY_COMPARE_WITH_TIMEOUT(downloads.rushStage(), DM::RushStopped,
                              kTimeoutMs);
    QVERIFY(downloads.rushTimedOut());
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Done), 2, kTimeoutMs);
  }

  // Which Python each job opens, the mode's count.
  void pythonOfJobs() {
    using DM = owl::jobs::DownloadManager;
    using owl::jobs::PythonKind;
    DM::Job job;
    // A post read, or its tags filled: gallery-dl.
    job.stage = DM::Stage::kIdentify;
    job.post = boardPost(false);
    QVERIFY(DM::pythonOf(job) == PythonKind::kGalleryDl);
    job.stage = DM::Stage::kDownload;
    job.fill = true;
    QVERIFY(DM::pythonOf(job) == PythonKind::kGalleryDl);
    {
      // rule34's with the user's key: its API, no Python.
      owl::connection::gallery::BoardLogins logins;
      QVERIFY(
          logins.setApiKey(QStringLiteral("rule34.xxx"),
                           QStringLiteral("&api_key=") +
                               QStringLiteral("0123456789abcdef").repeated(8) +
                               QStringLiteral("&user_id=42")));
      QVERIFY(!DM::pythonOf(job));
      job.fill = false;
      job.stage = DM::Stage::kIdentify;
      QVERIFY(!DM::pythonOf(job));
    }
    // A post's download, unread: gallery-dl.
    job.stage = DM::Stage::kDownload;
    QVERIFY(DM::pythonOf(job) == PythonKind::kGalleryDl);
    // Read: by its file's link, yt-dlp or libcurl.
    job.identified = true;
    job.engine = DM::Engine::kYtDlp;
    QVERIFY(DM::pythonOf(job) == PythonKind::kYtDlp);
    job.engine = DM::Engine::kCurl;
    QVERIFY(!DM::pythonOf(job));
    // A link: yt-dlp, or libcurl for a picture.
    job = DM::Job();
    job.engine = DM::Engine::kYtDlp;
    QVERIFY(DM::pythonOf(job) == PythonKind::kYtDlp);
    job.engine = DM::Engine::kCurl;
    QVERIFY(!DM::pythonOf(job));
  }

  // The threads at nice 10 out of the mode, 0 in it (yt-dlp inherits the
  // thread's). Going back up from 10 needs RLIMIT_NICE of 20 or more: an
  // Android app has 40, the cloud's runner 0.
  void rushRaisesThreads() {
    using DM = owl::jobs::DownloadManager;
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    DM downloads;
    downloads.setFolder(DM::Videos, dir.path());
    downloads.setRushSourceForTest(plentyFree,
                                   [] { return ytDlpWeighing(50 * kMiB); });
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v0")));
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.nices().size(), 1, kTimeoutMs);
    QCOMPARE(ytdlp.nices().constFirst(), QStringLiteral("10"));
    rlimit limit{};
    QCOMPARE(getrlimit(RLIMIT_NICE, &limit), 0);
    if (limit.rlim_cur < 20) {
      ytdlp.release();
      QSKIP("RLIMIT_NICE below 20: no thread may go back to nice 0");
    }
    downloads.prioritize();
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v1")));
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.nices().size(), 2, kTimeoutMs);
    QCOMPARE(ytdlp.nices().constLast(), QStringLiteral("0"));
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(countOf(downloads, DM::Done), 2, kTimeoutMs);
  }

  // What one manager stopped as it went is not the next one's: their runs
  // have numbers of their own (2026-12-24: the fifth of twoDownloadAtOnce()
  // stopped by the test before it, now and then).
  void theLastOnesStopIsNotOurs() {
    QTemporaryDir dir;
    for (int round = 0; round < 2; ++round) {
      FakeYtDlp held;  // Its run stopped by the manager's end.
      owl::jobs::DownloadManager downloads;
      downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
      // The second one goes on with the first's, as the app opened again.
      if (round == 0) {
        QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
      }
      QTRY_COMPARE_WITH_TIMEOUT(held.starts().size(), 1, kTimeoutMs);
      if (round == 0) continue;
      QTest::qWait(700);  // Past yt-dlp's look for a stop, each 200 ms.
      QCOMPARE(statusAt(downloads, 0),
               static_cast<int>(owl::jobs::DownloadManager::Running));
      downloads.remove(0);
    }
  }

  // Closing the app stops every run at once.
  void quittingStopsEveryRun() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    auto downloads = std::make_unique<owl::jobs::DownloadManager>();
    downloads->setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    constexpr int kRunning = owl::jobs::DownloadManager::kDefaultRunning;
    for (int i = 0; i < kRunning; ++i) {
      QVERIFY(downloads->download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), kRunning, kTimeoutMs);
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

  // Paused: yt-dlp stops, its work (the .part) stays; resumed, the next run
  // goes on in the same folder, and never two at once in it.
  void pauseKeepsTheWorkAndResumeGoesOnInIt() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 1, kTimeoutMs);
    downloads.pause(0);
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Paused));
    QVERIFY(!downloads.workPath(0).isEmpty());
    QVERIFY(QDir(downloads.workPath(0)).exists());
    downloads.resume(0);
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 2, kTimeoutMs);
    QCOMPARE(ytdlp.starts().at(1).section(u' ', 1, 1), downloads.workPath(0));
    QCOMPARE(ytdlp.starts().at(0).section(u' ', 1, 1), downloads.workPath(0));
    QVERIFY(!ytdlp.overlapped());
    downloads.cancel(0);
  }

  // yt-dlp runs through owl::async::process: listed while it runs, gone once
  // cancelled (the user, 2026-12-27: "a e b em owl::async::process").
  void runShowsInProcesses() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 1, kTimeoutMs);
    const auto ytdlps = [] {
      return static_cast<int>(
          std::ranges::count(owl::async::processes(), std::string("yt-dlp"),
                             &owl::async::process_info::name));
    };
    QTRY_COMPARE_WITH_TIMEOUT(ytdlps(), 1, kTimeoutMs);
    downloads.cancel(0);
    QTRY_COMPARE_WITH_TIMEOUT(ytdlps(), 0, kTimeoutMs);
  }

  // A progress line of the stopped run, late, doesn't take it out of pause.
  void aLateProgressLineDoesNotUnpause() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 1, kTimeoutMs);
    const qint64 pid = ytdlp.starts().at(0).section(u' ', 0, 0).toLongLong();
    downloads.pause(0);
    QTRY_VERIFY_WITH_TIMEOUT(!alive(pid), kTimeoutMs);
    QTest::qWait(300);  // What it had written arrives.
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Paused));
    downloads.cancel(0);
  }

  // Resumed while the stopped run still ends: it waits for it, and ends.
  void aResumeRightAfterAPauseStillCompletes() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 1, kTimeoutMs);
    downloads.pause(0);
    downloads.resume(0);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(QFileInfo(fileAt(downloads, 0)).absolutePath(), dir.path());
    QVERIFY(!ytdlp.overlapped());
  }

  // Kept paused for the next run of the app; nothing starts.
  void aPausedOneStaysPausedAfterRestart() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    {
      owl::jobs::DownloadManager downloads;
      downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
      QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 1, kTimeoutMs);
      downloads.pause(0);
    }
    owl::jobs::DownloadManager downloads;
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Paused));
    QCOMPARE(downloads.property("paused").toInt(), 1);
    QCOMPARE(downloads.active(), 0);
    QTest::qWait(500);
    QCOMPARE(ytdlp.starts().size(), 1);
    downloads.cancel(0);
  }

  // "Clear finished" leaves a paused one: it isn't finished.
  void clearingFinishedKeepsThePaused() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.download(QStringLiteral("https://x.test/a")));
    QVERIFY(downloads.download(QStringLiteral("https://x.test/b")));
    downloads.pause(1);   // a.
    downloads.cancel(0);  // b.
    downloads.clearFinished();
    QCOMPARE(downloads.rowCount({}), 1);
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Paused));
    QCOMPARE(downloads.linkAt(0), QStringLiteral("https://x.test/a"));
    downloads.cancel(0);
  }

  // Taken off the list, or cancelled, a paused one's work goes.
  void removingOrCancellingAPausedOneDropsItsWork() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.download(QStringLiteral("https://x.test/a")));
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 1, kTimeoutMs);
    downloads.pause(0);
    const QString first = downloads.workPath(0);
    QTRY_VERIFY(QDir(first).exists());
    downloads.remove(0);
    QTRY_VERIFY_WITH_TIMEOUT(!QDir(first).exists(), kTimeoutMs);
    QVERIFY(downloads.download(QStringLiteral("https://x.test/b")));
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 2, kTimeoutMs);
    downloads.pause(0);
    const QString second = downloads.workPath(0);
    downloads.cancel(0);
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Cancelled));
    QTRY_VERIFY_WITH_TIMEOUT(!QDir(second).exists(), kTimeoutMs);
  }

  // Pause all: every one waiting or running; a new one still starts. Resume
  // all: the oldest go first.
  void pauseAllAndResumeAll() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    for (int i = 0; i < 5; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Running),
        owl::jobs::DownloadManager::kDefaultRunning, kTimeoutMs);
    downloads.pauseAll();
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Paused), 5);
    QCOMPARE(downloads.active(), 0);
    QVERIFY(downloads.download(QStringLiteral("https://x.test/new")));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Running), kTimeoutMs);
    // The paused runs gone first: a resumed one waits for its own to end.
    for (const QString& start :
         ytdlp.starts().mid(0, owl::jobs::DownloadManager::kDefaultRunning)) {
      QTRY_VERIFY_WITH_TIMEOUT(!alive(start.section(u' ', 0, 0).toLongLong()),
                               kTimeoutMs);
    }
    downloads.resumeAll();
    // Six in all: the new one and the oldest run.
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Running),
        owl::jobs::DownloadManager::kDefaultRunning, kTimeoutMs);
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Queued),
             6 - owl::jobs::DownloadManager::kDefaultRunning);
    // The oldest (the last rows) run; the newest paused ones wait.
    QCOMPARE(statusAt(downloads, 5),
             static_cast<int>(owl::jobs::DownloadManager::Running));
    QCOMPARE(statusAt(downloads, 1),
             static_cast<int>(owl::jobs::DownloadManager::Queued));
    downloads.pauseAll();
  }

  // Paused just as it ends: either it saved (Done, the file there) or it
  // stopped (Paused, nothing there), never half of each.
  void pauseRacingTheEndStaysConsistent() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    downloads.pause(0);
    QTRY_VERIFY_WITH_TIMEOUT(
        statusAt(downloads, 0) == owl::jobs::DownloadManager::Done ||
            (statusAt(downloads, 0) == owl::jobs::DownloadManager::Paused &&
             ytdlp.starts().size() <= 1),
        kTimeoutMs);
    QTest::qWait(500);
    const bool saved =
        statusAt(downloads, 0) == owl::jobs::DownloadManager::Done;
    const bool any = !QDir(dir.path()).entryList(QDir::Files).isEmpty();
    QCOMPARE(any, saved);
  }

  // Cut by closing the app: they go on next time, in the same work.
  void runsCutByQuittingGoOnInTheirWork() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    QStringList works;
    {
      owl::jobs::DownloadManager downloads;
      downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
      // As many as run at once: each one cut.
      constexpr int kRunning = owl::jobs::DownloadManager::kDefaultRunning;
      for (int i = 0; i < kRunning; ++i) {
        QVERIFY(
            downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
      }
      QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), kRunning, kTimeoutMs);
      for (int row = 0; row < kRunning; ++row) {
        works.append(downloads.workPath(row));
      }
    }
    for (const QString& work : std::as_const(works))
      QVERIFY(QDir(work).exists());
    owl::jobs::DownloadManager downloads;
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(),
                              2 * owl::jobs::DownloadManager::kDefaultRunning,
                              kTimeoutMs);
    QStringList again;
    for (const QString& start :
         ytdlp.starts().mid(owl::jobs::DownloadManager::kDefaultRunning)) {
      again.append(start.section(u' ', 1, 1));
    }
    works.sort();
    again.sort();
    QCOMPARE(again, works);
    downloads.pauseAll();
  }

  // The folder is read when a run starts: a resumed one goes to the new one.
  void aResumedOneGoesToTheFolderOfNow() {
    FakeYtDlp ytdlp;
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 1, kTimeoutMs);
    downloads.pause(0);
    const QString later = dir.filePath(QStringLiteral("B"));
    QVERIFY(QDir().mkpath(later));
    downloads.setFolder(owl::jobs::DownloadManager::Videos, later);
    downloads.resume(0);
    ytdlp.release();
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(QFileInfo(fileAt(downloads, 0)).absolutePath(), later);
  }

  // A link to a picture goes by libcurl, not yt-dlp, into the pictures'
  // folder, under its link's name.
  void anImageGoesToPicturesByCurl() {
    FakeYtDlp ytdlp;
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), body());
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    downloads.setFolder(owl::jobs::DownloadManager::Videos,
                        dir.filePath(QStringLiteral("V")));
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("P"))) &&
            QDir().mkpath(dir.filePath(QStringLiteral("V"))));
    QVERIFY(
        downloads.download(server.url(QStringLiteral("/a.jpg")).toString()));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(fileAt(downloads, 0), dir.filePath(QStringLiteral("P/a.jpg")));
    QCOMPARE(contents(dir.filePath(QStringLiteral("P/a.jpg"))), body());
    QVERIFY(ytdlp.starts().isEmpty());
  }

  // Each download leaves its story in the log (the user, 2026-12-16: "O app
  // precisa de mais log"): queued with its link and engine, started, and
  // done with the time it took and the file.
  void aDownloadIsLogged() {
    FakeYtDlp ytdlp;
    HttpStub server;
    server.serve(QStringLiteral("/logged.jpg"), body());
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("P"))));
    const QString link = server.url(QStringLiteral("/logged.jpg")).toString();
    QVERIFY(downloads.download(link));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    owl::core::applog::AppLog::instance().flush();
    QStringList lines;
    for (const auto& line :
         owl::core::applog::AppLog::instance().ring().since(0)) {
      if (line.record.message.contains(link) ||
          line.record.message.contains(QStringLiteral("logged.jpg"))) {
        lines << line.record.message;
      }
    }
    const QString all = lines.join(u'\n');
    QVERIFY2(all.contains(QStringLiteral("queued: ") + link), qPrintable(all));
    QVERIFY2(all.contains(QStringLiteral("(curl)")), qPrintable(all));
    QVERIFY2(all.contains(QStringLiteral("started")), qPrintable(all));
    QVERIFY2(all.contains(QStringLiteral(" done in ")) &&
                 all.contains(dir.filePath(QStringLiteral("P/logged.jpg"))),
             qPrintable(all));
  }

  // A GIF moves: it goes with the videos.
  void aGifGoesToVideos() {
    FakeYtDlp ytdlp;
    HttpStub server;
    server.serve(QStringLiteral("/b.gif"), body());
    QTemporaryDir dir;
    QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("P"))) &&
            QDir().mkpath(dir.filePath(QStringLiteral("V"))));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    downloads.setFolder(owl::jobs::DownloadManager::Videos,
                        dir.filePath(QStringLiteral("V")));
    QVERIFY(
        downloads.download(server.url(QStringLiteral("/b.gif")).toString()));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(fileAt(downloads, 0), dir.filePath(QStringLiteral("V/b.gif")));
  }

  // The file there already: done, nothing asked of the server.
  void anImageAlreadyThereIsDone() {
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), body());
    QTemporaryDir dir;
    QFile kept(dir.filePath(QStringLiteral("a.jpg")));
    QVERIFY(kept.open(QIODevice::WriteOnly));
    kept.write("x");
    kept.close();
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures, dir.path());
    QVERIFY(
        downloads.download(server.url(QStringLiteral("/a.jpg")).toString()));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QVERIFY(server.requests().isEmpty());
  }

  // Paused halfway, the part stays; resumed, only the rest is asked for.
  void anImagePausesAndResumes() {
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), body(), {.chunk_ms = 50});
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures, dir.path());
    QVERIFY(
        downloads.download(server.url(QStringLiteral("/a.jpg")).toString()));
    QTRY_VERIFY_WITH_TIMEOUT(partSize(downloads.workPath(0)) > 0, kTimeoutMs);
    downloads.pause(0);
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Paused));
    QTest::qWait(500);
    QVERIFY(partSize(downloads.workPath(0)) > 0);
    downloads.resume(0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(contents(dir.filePath(QStringLiteral("a.jpg"))), body());
    QVERIFY(server.requests().last().value("range").startsWith("bytes="));
  }

  // The same picture asked twice at once: one file, both done.
  void theSameImageTwiceEndsInOneFile() {
    HttpStub server;
    server.serve(QStringLiteral("/a.jpg"), body(), {.chunk_ms = 20});
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures, dir.path());
    const QString link = server.url(QStringLiteral("/a.jpg")).toString();
    QVERIFY(downloads.download(link));
    QVERIFY(downloads.download(link));
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Done), 2, kTimeoutMs);
    QCOMPARE(fileAt(downloads, 0), fileAt(downloads, 1));
    QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 1);
    QCOMPARE(contents(dir.filePath(QStringLiteral("a.jpg"))), body());
  }

  // Android's folder picker answers with a tree URI: one on the phone's own
  // storage becomes the folder, by its path.
  void aTreeOnTheInternalStorageIsTaken() {
    owl::jobs::DownloadManager downloads;
    QVERIFY(downloads.setFolderFromTree(
        owl::jobs::DownloadManager::Pictures,
        QStringLiteral("content://com.android.externalstorage.documents/tree/"
                       "primary%3AX")));
    QCOMPARE(downloads.folderOf(owl::jobs::DownloadManager::Pictures),
             owl::storage::FileBrowser::storagePath() + QStringLiteral("/X"));
  }

  // An SD card (or another app's provider) can't be written by path:
  // refused, said so, the folder as it was.
  void aTreeElsewhereIsRefused() {
    owl::jobs::DownloadManager downloads;
    const QString before =
        downloads.folderOf(owl::jobs::DownloadManager::Videos);
    QSignalSpy refused(&downloads, &owl::jobs::DownloadManager::folderRefused);
    QVERIFY(!downloads.setFolderFromTree(
        owl::jobs::DownloadManager::Videos,
        QStringLiteral("content://com.android.externalstorage.documents/tree/"
                       "1234-5678%3ADCIM")));
    QCOMPARE(refused.count(), 1);
    QCOMPARE(downloads.folderOf(owl::jobs::DownloadManager::Videos), before);
  }

  // Settings' row asks for the picker, for its kind.
  void choosingAsksForTheKind() {
    owl::jobs::DownloadManager downloads;
    QSignalSpy asked(&downloads,
                     &owl::jobs::DownloadManager::folderChoiceAsked);
    downloads.chooseFolder(owl::jobs::DownloadManager::Videos);
    QCOMPARE(asked.count(), 1);
    QCOMPARE(asked.at(0).at(0).value<owl::jobs::DownloadManager::FolderKind>(),
             owl::jobs::DownloadManager::Videos);
  }

  // --- An image board's post (the script's trigger, 2026-11-25) ---

  // An image board's post goes through gallery-dl even with its tags (the
  // user, 2026-12-14: "Faz o app baixar pelo gallery dl se for img board"):
  // it reads the file's link from the site, where the script's guess can
  // name an extension the server doesn't have (404).
  void aPostWithTagsGoesThroughGalleryDl() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("ok");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    QDir().mkpath(dir.filePath(QStringLiteral("P")));
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v.mp4")),
                            QUrl(), QStringLiteral("rule34 1"), false,
                            boardPost(true)) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QVERIFY(ytdlp.starts().isEmpty());
    QCOMPARE(QFileInfo(fileAt(downloads, 0)).absolutePath(),
             dir.filePath(QStringLiteral("P")));
    // The script's tags, with their types, not the .json's (tags=false:
    // none there).
    const auto kept = db.postOfFile(fileAt(downloads, 0));
    QVERIFY(kept.has_value());
    QVERIFY(kept->info.tags.contains(owl::library::post::PostTag{
        QStringLiteral("creator"), QStringLiteral("someone")}));
  }

  // gallery-dl failing, a post with its tags: downloaded as any link
  // (yt-dlp here), then imported with the script's tags.
  void aPostWithTagsIsImported() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("fail");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos,
                        dir.filePath(QStringLiteral("V")));
    QDir().mkpath(dir.filePath(QStringLiteral("V")));
    const owl::library::post::PostInfo post = boardPost(true);
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v.mp4")),
                            QUrl(), QStringLiteral("rule34 1"), false,
                            post) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(downloads.postAt(0), post.post.toString());
    const std::optional<owl::library::database::MediaDb::KeptPost> kept =
        db.postOfFile(fileAt(downloads, 0));
    QVERIFY(kept.has_value());
    QVERIFY(kept->info.tags.contains(
        owl::library::post::PostTag{QString(), QStringLiteral("landscape")}));
    // The fake's file isn't a real MP4: the write fails, so it may be
    // damaged and is downloaded again (the user's call), its tags then in
    // the app only.
    QCOMPARE(ytdlp.starts().size(), 2);
    QCOMPARE(detailAt(downloads, 0), QStringLiteral("Tags in the app only"));
  }

  // Without tags (an old script): gallery-dl brings the file and its tags.
  void aPostWithoutTagsGoesThroughGalleryDl() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("ok");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    QDir().mkpath(dir.filePath(QStringLiteral("P")));
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/a.jpg")),
                            QUrl(), QStringLiteral("rule34 1"), false,
                            boardPost(false)) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QVERIFY(ytdlp.starts().isEmpty());
    QCOMPARE(QFileInfo(fileAt(downloads, 0)).absolutePath(),
             dir.filePath(QStringLiteral("P")));
    QVERIFY(db.postOfFile(fileAt(downloads, 0)).has_value());
  }

  // gallery-dl reads rule34's API, not the post's page (tags=false): its
  // .json has the tags without their types. With the user's key they come
  // from the API with them (fields=tag_info), in place of the .json's.
  void galleryDownloadTypesTagsByTheApi() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("ok");
    const QJsonObject apiPost{
        {QStringLiteral("id"), 1},
        {QStringLiteral("hash"),
         QStringLiteral("e431232a1ac65c22ef3c7da9fa9cdb15")},
        {QStringLiteral("tag_info"),
         QJsonArray{
             QJsonObject{
                 {QStringLiteral("tag"), QStringLiteral("rouge_the_bat")},
                 {QStringLiteral("type"), QStringLiteral("character")}},
             QJsonObject{{QStringLiteral("tag"), QStringLiteral("solo")},
                         {QStringLiteral("type"), QStringLiteral("tag")}}}}};
    HttpStub api;
    api.serve(
        QStringLiteral("/index.php"),
        QJsonDocument(QJsonArray{apiPost}).toJson(QJsonDocument::Compact));
    owl::connection::gallery::tagapi::setApiUrl(
        api.url(QStringLiteral("/index.php")));
    owl::connection::gallery::BoardLogins logins;
    QVERIFY(
        logins.setApiKey(QStringLiteral("rule34.xxx"),
                         QStringLiteral("&api_key=") +
                             QStringLiteral("0123456789abcdef").repeated(8) +
                             QStringLiteral("&user_id=42")));
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    QDir().mkpath(dir.filePath(QStringLiteral("P")));
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/a.jpg")),
                            QUrl(), QStringLiteral("rule34 1"), false,
                            boardPost(false)) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QVERIFY(ytdlp.starts().isEmpty());
    const auto kept = db.postOfFile(fileAt(downloads, 0));
    QVERIFY(kept.has_value());
    QVERIFY(kept->info.tags.contains(owl::library::post::PostTag{
        QStringLiteral("character"), QStringLiteral("rouge_the_bat")}));
    QVERIFY(kept->info.tags.contains(
        owl::library::post::PostTag{QString(), QStringLiteral("solo")}));
    QVERIFY(!api.targets().isEmpty());
    QVERIFY(api.targets().front().contains(QStringLiteral("fields=tag_info")));
    QVERIFY(api.targets().front().contains(QStringLiteral("id=1")));
    logins.clearApiKey(QStringLiteral("rule34.xxx"));
    owl::connection::gallery::tagapi::setApiUrl({});
  }

  // gallery-dl failing, the download still happens, today's way, untagged.
  void galleryDlFailureFallsBack() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("fail");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos,
                        dir.filePath(QStringLiteral("V")));
    QDir().mkpath(dir.filePath(QStringLiteral("V")));
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v")), QUrl(),
                            QStringLiteral("rule34 1"), false,
                            boardPost(false)) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(ytdlp.starts().size(), 1);
    QCOMPARE(detailAt(downloads, 0), QStringLiteral("No tags"));
  }

  // The same post twice, once from a search (its link carries &tags=…):
  // one download, kept under the post's own page (the user, 2026-12-22:
  // "ainda está tendo vários downloads repetidos").
  void theSamePostTwiceIsOneDownload() {
    FakeYtDlp ytdlp;
    useFakeGalleryDl("hang");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    owl::library::post::PostInfo searched = boardPost(true);
    searched.post.setQuery(searched.post.query() +
                           QStringLiteral("&tags=landscape"));
    const int first =
        downloads.queue(QUrl(QStringLiteral("https://x.test/v.mp4")), QUrl(),
                        QStringLiteral("rule34 1"), false, searched);
    QVERIFY(first > 0);
    const int again =
        downloads.queue(QUrl(QStringLiteral("https://x.test/v.mp4")), QUrl(),
                        QStringLiteral("rule34 1"), false, boardPost(true));
    QCOMPARE(again, first);
    QCOMPARE(downloads.rowCount({}), 1);
    QCOMPARE(downloads.postAt(0), boardPost(true).post.toString());
    QVERIFY(downloads.postStatus(boardPost(true).post).has_value());
    downloads.cancel(0);
    QTRY_COMPARE(statusAt(downloads, 0),
                 static_cast<int>(owl::jobs::DownloadManager::Cancelled));
    // Cancelled: asked again, it goes again.
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v.mp4")),
                            QUrl(), QStringLiteral("rule34 1"), false,
                            boardPost(true)) != first);
    QCOMPARE(downloads.rowCount({}), 2);
    downloads.cancel(0);
  }

  // A post is identified first (gallery-dl, the metadata only: the file's
  // link, its md5 and its tags), then its file downloaded by its link, on
  // the download threads.
  void aPostIsIdentifiedThenDownloaded() {
    FakeYtDlp ytdlp;
    HttpStub server;
    QImage picture(32, 24, QImage::Format_RGB32);
    picture.fill(Qt::darkGreen);
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    QVERIFY(buffer.open(QIODevice::WriteOnly) && picture.save(&buffer, "JPG"));
    server.serve(QStringLiteral("/f/a.jpg"), jpeg);
    useFakeGalleryDl("ok");
    qputenv("FAKE_FILE_URL",
            server.url(QStringLiteral("/f/a.jpg")).toString().toUtf8());
    QTemporaryDir dir;
    const QString args = dir.filePath(QStringLiteral("args.json"));
    qputenv("FAKE_ARGS", args.toUtf8());
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    QDir().mkpath(dir.filePath(QStringLiteral("P")));
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/a.jpg")),
                            QUrl(), QStringLiteral("rule34 1"), false,
                            boardPost(false)) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    qunsetenv("FAKE_ARGS");
    QVERIFY(contents(args).contains("--no-download"));
    // A JPEG: its tags written into it, downloaded once.
    QVERIFY(!QImage(fileAt(downloads, 0)).isNull());
    QCOMPARE(server.targets().size(), 1);
    QVERIFY(ytdlp.starts().isEmpty());
    const auto kept = db.postOfFile(fileAt(downloads, 0));
    QVERIFY(kept.has_value());
    QVERIFY(kept->info.tags.contains(
        owl::library::post::PostTag{QString(), QStringLiteral("landscape")}));
  }

  // Identifying doesn't hold the downloads: two posts being read while two
  // links download, the rest waiting.
  void identifyingDoesNotHoldTheDownloads() {
    FakeYtDlp ytdlp;
    useFakeGalleryDl("hang");
    owl::jobs::DownloadManager downloads;
    for (int i = 0; i < 3; ++i) {
      owl::library::post::PostInfo post = boardPost(false);
      post.id = QString::number(100 + i);
      post.post = owl::library::post::postUrlFor(post.site, post.id);
      QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/p%1").arg(i)),
                              QUrl(), QStringLiteral("rule34 %1").arg(post.id),
                              false, post) > 0);
    }
    for (int i = 0; i < 3; ++i) {
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v%1").arg(i)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(ytdlp.starts().size(), 2, kTimeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Running), 4, kTimeoutMs);
    QCOMPARE(countOf(downloads, owl::jobs::DownloadManager::Queued), 2);
    for (int row = 0; row < downloads.rowCount({}); ++row)
      downloads.cancel(row);
    QTRY_COMPARE_WITH_TIMEOUT(
        countOf(downloads, owl::jobs::DownloadManager::Cancelled), 6,
        kTimeoutMs);
  }

  // A file the app has under another post (the board's md5, from the
  // identification): nothing downloaded.
  void aFileTheAppHasIsNotDownloadedAgain() {
    FakeYtDlp ytdlp;
    HttpStub server;
    server.serve(QStringLiteral("/f/a.jpg"), body());
    useFakeGalleryDl("ok");
    qputenv("FAKE_FILE_URL",
            server.url(QStringLiteral("/f/a.jpg")).toString().toUtf8());
    const QString md5 = QStringLiteral("e431232a1ac65c22ef3c7da9fa9cdb15");
    qputenv("FAKE_MD5", md5.toUtf8());
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::library::post::PostInfo other = boardPost(true);
    other.id = QStringLiteral("77");
    other.post = owl::library::post::postUrlFor(other.site, other.id);
    other.md5 = md5;
    const QString kept = dir.filePath(QStringLiteral("old.jpg"));
    QVERIFY(db.putPost({kept, QStringLiteral("ab"), other}));
    owl::jobs::DownloadManager downloads;
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/a.jpg")),
                            QUrl(), QStringLiteral("rule34 1"), false,
                            boardPost(false)) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(detailAt(downloads, 0), QStringLiteral("Already downloaded"));
    QCOMPARE(fileAt(downloads, 0), kept);
    QVERIFY(server.targets().isEmpty());
    QVERIFY(ytdlp.starts().isEmpty());
  }

  // A post the app already has: nothing downloaded again.
  void aPostAlreadyDownloadedIsNotFetched() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    const QString kept = dir.filePath(QStringLiteral("old.mp4"));
    QVERIFY(db.putPost({kept, QStringLiteral("ab"), boardPost(true)}));
    owl::jobs::DownloadManager downloads;
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v.mp4")),
                            QUrl(), QStringLiteral("rule34 1"), false,
                            boardPost(true)) > 0);
    QTRY_COMPARE(statusAt(downloads, 0),
                 static_cast<int>(owl::jobs::DownloadManager::Done));
    QCOMPARE(detailAt(downloads, 0), QStringLiteral("Already downloaded"));
    QCOMPARE(fileAt(downloads, 0), kept);
    QVERIFY(ytdlp.starts().isEmpty());
  }

  // What a gallery-dl run killed with the app left goes at the next start.
  void galleryDlLeftoversGoAtStart() {
    QString leftover;
    {
      owl::jobs::DownloadManager downloads;
      QVERIFY(downloads.download(QStringLiteral("https://x.test/v")));
      const QDir root =
          QFileInfo(QFileInfo(downloads.workPath(0)).absolutePath())
              .absolutePath();
      leftover = root.filePath(QStringLiteral("gallerydl/7"));
      QVERIFY(QDir().mkpath(leftover));
      downloads.cancel(0);
    }
    owl::jobs::DownloadManager again;
    QTRY_VERIFY(!QFileInfo::exists(leftover));
  }

  // A download done before the posts' tags: filled in from its title's id.
  void fillTagsForAnOldDownload() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("ok");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos,
                        dir.filePath(QStringLiteral("V")));
    QDir().mkpath(dir.filePath(QStringLiteral("V")));
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v")), QUrl(),
                            QStringLiteral("rule34 1"), false) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QVERIFY(downloads.canFillTags(0));
    downloads.fillTags(0);
    QTRY_VERIFY_WITH_TIMEOUT(db.postOfFile(fileAt(downloads, 0)).has_value(),
                             kTimeoutMs);
    // canFillTags() is false from the start of the filling: the post is what
    // comes at its end, after the database's.
    QTRY_COMPARE(
        downloads.postAt(0),
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1"));
    QVERIFY(!downloads.canFillTags(0));
  }

  // With rule34's API key (the script's POST /v1/login), the tags come from
  // the API with their types, never from gallery-dl (which fails here: the
  // post's page it reads is behind Cloudflare's challenge).
  void fillTagsByTheApi() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("fail");
    const QJsonObject apiPost{
        {QStringLiteral("id"), 1},
        {QStringLiteral("hash"),
         QStringLiteral("e431232a1ac65c22ef3c7da9fa9cdb15")},
        {QStringLiteral("tag_info"),
         QJsonArray{
             QJsonObject{
                 {QStringLiteral("tag"), QStringLiteral("rouge_the_bat")},
                 {QStringLiteral("type"), QStringLiteral("character")}},
             QJsonObject{{QStringLiteral("tag"), QStringLiteral("solo")},
                         {QStringLiteral("type"), QStringLiteral("tag")}}}}};
    HttpStub api;
    api.serve(
        QStringLiteral("/index.php"),
        QJsonDocument(QJsonArray{apiPost}).toJson(QJsonDocument::Compact));
    owl::connection::gallery::tagapi::setApiUrl(
        api.url(QStringLiteral("/index.php")));
    owl::connection::gallery::BoardLogins logins;
    QVERIFY(
        logins.setApiKey(QStringLiteral("rule34.xxx"),
                         QStringLiteral("&api_key=") +
                             QStringLiteral("0123456789abcdef").repeated(8) +
                             QStringLiteral("&user_id=42")));
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos,
                        dir.filePath(QStringLiteral("V")));
    QDir().mkpath(dir.filePath(QStringLiteral("V")));
    QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v")), QUrl(),
                            QStringLiteral("rule34 1"), false) > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    downloads.fillTags(0);
    QTRY_VERIFY_WITH_TIMEOUT(db.postOfFile(fileAt(downloads, 0)).has_value(),
                             kTimeoutMs);
    const auto kept = db.postOfFile(fileAt(downloads, 0));
    QVERIFY(kept->info.tags.contains(owl::library::post::PostTag{
        QStringLiteral("character"), QStringLiteral("rouge_the_bat")}));
    QVERIFY(api.targets().front().contains(QStringLiteral("fields=tag_info")));
    logins.clearApiKey(QStringLiteral("rule34.xxx"));
    owl::connection::gallery::tagapi::setApiUrl({});
  }

  // The intent's post (Image Board Helper's POST_URL, POST_SITE and
  // POST_ID extras): no tags in an intent, so gallery-dl brings them.
  void anIntentPostGoesThroughGalleryDl() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("ok");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    QDir().mkpath(dir.filePath(QStringLiteral("P")));
    const QString page =
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1");
    QVERIFY(downloads.downloadPost(QStringLiteral(" https://x.test/a.jpg "),
                                   false, page, QStringLiteral("rule34.xxx"),
                                   QStringLiteral("1")));
    QCOMPARE(downloads.postAt(0), page);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QVERIFY(ytdlp.starts().isEmpty());
    QVERIFY(db.postOfFile(fileAt(downloads, 0)).has_value());
  }

  // --- Every Image Board Helper download in the database (the search's
  // task 12): each route ends with the post and its tags found by the
  // search, at once, without a walk of the folder.

  // The server's route (ScriptBridge): the post as the protocol writes it,
  // gallery-dl's JSON with the tags by type (tst_scriptbridge's queuesAPost).
  void aScriptPostIsSearchable() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    // The file by its link, the tags the script's (gallery-dl, which would
    // bring its own, fails here).
    useFakeGalleryDl("fail");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos,
                        dir.filePath(QStringLiteral("V")));
    QDir().mkpath(dir.filePath(QStringLiteral("V")));
    const QUrl page(
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=12"));
    QVERIFY(downloads.queueScriptPost(
                QUrl(QStringLiteral("https://x.test/a.mp4")),
                QUrl(QStringLiteral("https://rule34.xxx/")), QString(), false,
                page,
                "{\"category\":\"rule34\",\"id\":\"12\",\"rating\":"
                "\"Explicit\",\"tags_artist\":\"an_artist\",\"tags_general\":"
                "\"blue_sky\"}") > 0);
    QCOMPARE(downloads.postAt(0), page.toString());
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    const QString file = fileAt(downloads, 0);
    QCOMPARE(searchFinds(db, QStringLiteral("blue_sky")), QStringList({file}));
    QCOMPARE(searchFinds(db, QStringLiteral("creator:an_artist")),
             QStringList({file}));
    const QList<owl::library::database::MediaDb::Candidate> hit = db.candidates(
        owl::library::search::SearchQuery::parse(QStringLiteral("blue_sky")),
        QStringLiteral("video"), 500);
    QCOMPARE(hit.size(), 1);
    QCOMPARE(hit.at(0).title, QFileInfo(file).fileName());
  }

  // --- The server's /v1/known and /v1/cancel (ScriptBridge).

  // A post's page tells its newest download; none for a page never asked.
  void aPostPageTellsItsDownload() {
    FakeYtDlp ytdlp;
    useFakeGalleryDl("fail");
    owl::jobs::DownloadManager downloads;
    const QUrl page(
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=12"));
    QVERIFY(!downloads.postStatus(page).has_value());
    QVERIFY(downloads.queueScriptPost(
                QUrl(QStringLiteral("https://x.test/a.mp4")), QUrl(), QString(),
                false, page,
                "{\"category\":\"rule34\",\"id\":\"12\",\"tags_general\":"
                "\"blue_sky\"}") > 0);
    const auto waiting = downloads.postStatus(page);
    QVERIFY(waiting.has_value());
    QVERIFY(*waiting == owl::jobs::DownloadManager::Queued ||
            *waiting == owl::jobs::DownloadManager::Running);
    QVERIFY(!downloads
                 .postStatus(QUrl(QStringLiteral(
                     "https://rule34.xxx/index.php?page=post&s=view&id=13")))
                 .has_value());
    downloads.cancel(0);
    QCOMPARE(downloads.postStatus(page),
             std::optional(owl::jobs::DownloadManager::Cancelled));
    // Asked again: the newest one counts.
    QVERIFY(downloads.queueScriptPost(
                QUrl(QStringLiteral("https://x.test/a.mp4")), QUrl(), QString(),
                false, page, "{\"category\":\"rule34\",\"id\":\"12\"}") > 0);
    QVERIFY(downloads.postStatus(page) !=
            std::optional(owl::jobs::DownloadManager::Cancelled));
    downloads.cancel(0);
  }

  // By its id: one waiting or running stops, once; an unknown id, nothing.
  void cancelByIdStopsOne() {
    FakeYtDlp ytdlp;
    owl::jobs::DownloadManager downloads;
    const int id = downloads.queueScriptPost(
        QUrl(QStringLiteral("https://x.test/a.mp4")), QUrl(), QString(), false,
        QUrl(), QByteArray());
    QVERIFY(id > 0);
    QVERIFY(!downloads.cancelById(id + 1000));
    QVERIFY(!downloads.cancelById(0));
    QVERIFY(downloads.cancelById(id));
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Cancelled));
    QVERIFY(!downloads.cancelById(id));
  }

  // One done stays done.
  void cancelByIdLeavesADoneOne() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    QTemporaryDir dir;
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Videos, dir.path());
    const int id = downloads.queueScriptPost(
        QUrl(QStringLiteral("https://x.test/a.mp4")), QUrl(), QString(), false,
        QUrl(), QByteArray());
    QVERIFY(id > 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QVERIFY(!downloads.cancelById(id));
    QCOMPARE(statusAt(downloads, 0),
             static_cast<int>(owl::jobs::DownloadManager::Done));
  }

  // Without its page, the server's download is a plain one: no post.
  void aScriptDownloadWithoutAPostIsPlain() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    owl::jobs::DownloadManager downloads;
    QVERIFY(downloads.queueScriptPost(
                QUrl(QStringLiteral("https://x.test/a.mp4")), QUrl(), QString(),
                false, QUrl(), QByteArray()) > 0);
    QVERIFY(downloads.postAt(0).isEmpty());
    downloads.cancel(0);
  }

  // The intent's route (MODE=download with POST_URL, POST_SITE, POST_ID).
  void anIntentPostIsSearchable() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("ok");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    QDir().mkpath(dir.filePath(QStringLiteral("P")));
    QVERIFY(downloads.downloadPost(
        QStringLiteral("https://x.test/a.jpg"), false,
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1"),
        QStringLiteral("rule34.xxx"), QStringLiteral("1")));
    QTRY_COMPARE_WITH_TIMEOUT(
        statusAt(downloads, 0),
        static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    QCOMPARE(searchFinds(db, QStringLiteral("landscape")),
             QStringList({fileAt(downloads, 0)}));
  }

  // The reduce route (MODE=reduce): the same download, handed to the
  // conversion once saved, and searchable as the others.
  void aReducePostIsSearchable() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("ok");
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    owl::jobs::DownloadManager downloads;
    downloads.setFolder(owl::jobs::DownloadManager::Pictures,
                        dir.filePath(QStringLiteral("P")));
    QDir().mkpath(dir.filePath(QStringLiteral("P")));
    QSignalSpy saved(&downloads, &owl::jobs::DownloadManager::saved);
    QVERIFY(downloads.downloadPost(
        QStringLiteral("https://x.test/a.jpg"), true,
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1"),
        QStringLiteral("rule34.xxx"), QStringLiteral("1")));
    QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, kTimeoutMs);
    QVERIFY(saved.at(0).at(1).toBool());
    QCOMPARE(searchFinds(db, QStringLiteral("landscape")),
             QStringList({fileAt(downloads, 0)}));
  }

  // A page that isn't a web link: made from the site and the id, as the
  // server's post without one.
  void anIntentPostWithoutItsPageGetsOne() {
    useFakeGalleryDl("ok");
    owl::jobs::DownloadManager downloads;
    QVERIFY(downloads.downloadPost(QStringLiteral("https://x.test/a.jpg"),
                                   false, QStringLiteral("javascript:x"),
                                   QStringLiteral("gelbooru.com"),
                                   QStringLiteral("9")));
    QCOMPARE(
        downloads.postAt(0),
        QStringLiteral("https://gelbooru.com/index.php?page=post&s=view&id=9"));
    downloads.cancel(0);
  }

  // Without the site or the id there is no post: today's download.
  void anIntentWithoutAPostIsAPlainDownload() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    owl::jobs::DownloadManager downloads;
    QVERIFY(downloads.downloadPost(
        QStringLiteral("https://x.test/v.mp4"), false,
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=1"),
        QString(), QStringLiteral("1")));
    QVERIFY(downloads.postAt(0).isEmpty());
    QTRY_COMPARE(ytdlp.starts().size(), 1);
    QVERIFY(!downloads.downloadPost(QStringLiteral("not a link"), false,
                                    QString(), QStringLiteral("rule34.xxx"),
                                    QStringLiteral("1")));
  }

  // The post comes back with the list.
  void aPostSurvivesARestart() {
    FakeYtDlp ytdlp;
    ytdlp.release();
    useFakeGalleryDl("fail");  // By the link: yt-dlp's record.
    QTemporaryDir dir;
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    {
      owl::jobs::DownloadManager downloads;
      downloads.setFolder(owl::jobs::DownloadManager::Videos,
                          dir.filePath(QStringLiteral("V")));
      QDir().mkpath(dir.filePath(QStringLiteral("V")));
      QVERIFY(downloads.queue(QUrl(QStringLiteral("https://x.test/v.mp4")),
                              QUrl(), QStringLiteral("rule34 1"), false,
                              boardPost(true)) > 0);
      QTRY_COMPARE_WITH_TIMEOUT(
          statusAt(downloads, 0),
          static_cast<int>(owl::jobs::DownloadManager::Done), kTimeoutMs);
    }
    owl::jobs::DownloadManager again;
    QCOMPARE(again.postAt(0), boardPost(true).post.toString());
    // The file's record (reflect-cpp, downloads.json): the post's tags and
    // what the import did, back with the list.
    QCOMPARE(detailAt(again, 0), QStringLiteral("Tags in the app only"));
    QVERIFY(!again.canRetry(0));
  }
};

QTEST_MAIN(TestDownloadManager)
#include "tst_downloadmanager.moc"

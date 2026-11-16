// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "downloadmanager.h"

namespace {

int statusAt(const DownloadManager& downloads, int row) {
  return downloads.data(downloads.index(row), DownloadManager::kStatusRole)
      .toInt();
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
};

QTEST_MAIN(TestDownloadManager)
#include "tst_downloadmanager.moc"

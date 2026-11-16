// SPDX-License-Identifier: BSD-3-Clause

#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QQuickItem>
#include <QStandardPaths>
#include <QTest>
#include <QVariant>

#include "downloadmanager.h"
#include "uiharness.h"

namespace {

int statusAt(const DownloadManager& downloads, int row) {
  return downloads.data(downloads.index(row), DownloadManager::kStatusRole)
      .toInt();
}

// A download cancelled at once, shown in the Downloads tab.
struct Scene {
  DownloadManager downloads;
  UiHarness ui;  // After the list: its items go first.

  bool open() {
    if (!downloads.download(QStringLiteral("https://x.test/v"))) return false;
    downloads.cancel(0);
    return ui.load(QStringLiteral("MediaPlayer"),
                   QStringLiteral("DownloadsView"),
                   {{QStringLiteral("downloads"),
                     QVariant::fromValue(&downloads)}}) != nullptr;
  }

  QQuickItem* entry() const { return ui.find(QStringLiteral("dl0")); }
};

}  // namespace

// The Downloads tab's ↺ and menu (the user's request of 2026-11-16) as the
// finger uses them.
class TestUiDownloads : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  // A cancelled one wears ↺; a tap queues it again.
  void theRetryButtonQueuesItAgain() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.entry());
    QQuickItem* retry =
        UiHarness::inside(scene.entry(), QStringLiteral("dlRetry"));
    QVERIFY(retry && retry->isVisible());
    scene.ui.shot(QStringLiteral("cancelled"));
    scene.ui.tap(retry);
    QTRY_VERIFY(statusAt(scene.downloads, 0) == DownloadManager::Queued ||
                statusAt(scene.downloads, 0) == DownloadManager::Running);
    QTRY_VERIFY(!UiHarness::inside(scene.entry(), QStringLiteral("dlRetry"))
                     ->isVisible());
    scene.downloads.cancel(0);
  }

  // Held: the menu offers what applies; Copy link copies its page.
  void theMenuCopiesTheLink() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.entry());
    scene.ui.hold(scene.entry());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("menuCopy")) &&
                scene.ui.find(QStringLiteral("menuCopy"))->isVisible());
    scene.ui.shot(QStringLiteral("menu"));
    QVERIFY(scene.ui.find(QStringLiteral("menuRetry"))->isVisible());
    QVERIFY(!scene.ui.find(QStringLiteral("menuCancel"))->isVisible());
    QVERIFY(!scene.ui.find(QStringLiteral("menuPlay"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("menuCopy")));
    QTRY_COMPARE(QGuiApplication::clipboard()->text(),
                 QStringLiteral("https://x.test/v"));
  }

  // Held: "Remove from the list" takes it off.
  void theMenuRemovesIt() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.entry());
    scene.ui.hold(scene.entry());
    QTRY_VERIFY(scene.ui.find(QStringLiteral("menuRemove")) &&
                scene.ui.find(QStringLiteral("menuRemove"))->isVisible());
    scene.ui.tap(scene.ui.find(QStringLiteral("menuRemove")));
    QTRY_COMPARE(scene.downloads.rowCount({}), 0);
  }
};

QTEST_MAIN(TestUiDownloads)
#include "tst_ui_downloads.moc"

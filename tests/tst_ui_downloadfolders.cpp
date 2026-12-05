// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QVariant>

#include "downloadmanager.h"
#include "uiharness.h"

namespace {

// Settings' downloads folders, on a real DownloadManager.
struct Scene {
  owl::jobs::DownloadManager downloads;
  UiHarness ui;  // After the list: its items go first.

  bool open() {
    QQuickItem* view = ui.load(
        QStringLiteral("MediaPlayer"), QStringLiteral("DownloadFolders"),
        {{QStringLiteral("downloads"), QVariant::fromValue(&downloads)}});
    return view != nullptr;
  }

  QQuickItem* find(const char* name) const {
    return ui.find(QLatin1String(name));
  }
};

}  // namespace

// Where videos and pictures are saved (the user's request of 2026-11-18),
// as the finger uses it.
class TestUiDownloadFolders : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() { QSettings().remove(QStringLiteral("downloads")); }

  // A tap on a row asks for Android's folder picker, for its kind.
  void tappingARowAsksForItsFolder() {
    Scene scene;
    QVERIFY(scene.open());
    QSignalSpy asked(&scene.downloads,
                     &owl::jobs::DownloadManager::folderChoiceAsked);
    QTRY_VERIFY(scene.find("folderPictures") &&
                scene.find("folderPictures")->isVisible());
    scene.ui.tap(scene.find("folderPictures"));
    QTRY_COMPARE(asked.count(), 1);
    QCOMPARE(asked.at(0).at(0).value<owl::jobs::DownloadManager::FolderKind>(),
             owl::jobs::DownloadManager::Pictures);
    scene.ui.shot(QStringLiteral("folders"));
  }

  // A folder set shows by its name.
  void aNewFolderShowsItsName() {
    QTemporaryDir dir;
    const QString clips = dir.filePath(QStringLiteral("Clips"));
    QVERIFY(QDir().mkpath(clips));
    Scene scene;
    QVERIFY(scene.open());
    scene.downloads.setFolder(owl::jobs::DownloadManager::Videos, clips);
    QTRY_VERIFY(scene.find("folderVideos") &&
                scene.find("folderVideos")
                    ->property("text")
                    .toString()
                    .contains(QStringLiteral("Clips")));
  }

  // A folder off the phone's own storage: said under the rows, until the
  // next tap.
  void aFolderElsewhereIsRefused() {
    Scene scene;
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.find("folderRefused"));
    QVERIFY(!scene.find("folderRefused")->isVisible());
    scene.downloads.setFolderFromTree(
        owl::jobs::DownloadManager::Videos,
        QStringLiteral("content://com.android.externalstorage.documents/tree/"
                       "1234-5678%3ADCIM"));
    QTRY_VERIFY(scene.find("folderRefused")->isVisible());
    scene.ui.shot(QStringLiteral("refused"));
    scene.ui.tap(scene.find("folderVideos"));
    QTRY_VERIFY(!scene.find("folderRefused")->isVisible());
  }
};

QTEST_MAIN(TestUiDownloadFolders)
#include "tst_ui_downloadfolders.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include "mediadb.h"
#include "preferences.h"
#include "tagscan.h"
#include "thumbservice.h"
#include "thumbservice_stub.h"
#include "uiharness.h"

namespace {

// The settings' thumbnail rows on the tests' ThumbService (stubs/), which
// tells a redo as an empty factsChanged.
struct Scene {
  owl::core::Preferences prefs{
      nullptr};  // The app's singleton, which the rows read.
  owl::media::thumbs::ThumbService
      thumbs;  // instance(), what ThumbLevel.redoAll() reaches.
  // What the app keeps of the files, for the same redo: an empty folder's.
  QTemporaryDir dir;
  owl::library::database::MediaDb db{dir.filePath(QStringLiteral("media.db"))};
  owl::jobs::TagScan scan{nullptr};
  UiHarness ui;  // Last: its items go first.

  QQuickItem* root = nullptr;

  Scene() { scan.setFolder(dir.path()); }

  bool open() {
    root = ui.load(QStringLiteral("Ui"), QStringLiteral("ThumbSettings"), {});
    return root != nullptr;
  }

  QObject* dialog() const {
    return root->findChild<QObject*>(QStringLiteral("thumbCacheDialog"));
  }

  QQuickItem* find(const char* name) const {
    return ui.find(QString::fromLatin1(name));
  }
};

QList<QUrl> files(int count) {
  QList<QUrl> all;
  for (int i = 0; i < count; ++i) {
    all.append(QUrl(QStringLiteral("file:///%1.jpg").arg(i)));
  }
  return all;
}

}  // namespace

// Compress thumbnails, the thumbnail cache and Redo thumbnails
// (ThumbSettings.qml), as the finger uses them.
class TestUiThumbSettings : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
    owl::media::thumbs::thumbsMissing().clear();
  }

  // On at first, small pages; the switch turns the sharper ones on and the
  // small ones back again.
  void theSwitchFlipsCompression() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* toggle = scene.find("compressThumbs");
    QVERIFY(toggle);
    QVERIFY(toggle->property("on").toBool());
    scene.ui.tap(toggle);
    QTRY_VERIFY(!scene.prefs.compressThumbs());
    QTRY_VERIFY(!toggle->property("on").toBool());
    scene.ui.shot(QStringLiteral("plain"));
    scene.ui.tap(toggle);
    QTRY_VERIFY(scene.prefs.compressThumbs());
  }

  // The button makes every thumbnail missing, over the whole app: the
  // dialog stays until it ends, and then closes (the user, 2026-12-24).
  void theCacheIsMadeToTheEnd() {
    Scene scene;
    owl::media::thumbs::thumbsMissing() = files(60);
    QVERIFY(scene.open());
    scene.ui.tap(scene.find("createThumbCache"));
    QObject* dialog = scene.dialog();
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("opened").toBool());
    const QQuickItem* title = scene.find("thumbCacheTitle");
    const QQuickItem* count = scene.find("thumbCacheCount");
    const QQuickItem* bar = scene.find("thumbCacheBar");
    QVERIFY(title && count && bar);
    QTRY_VERIFY(count->property("text").toString().contains("of 60"));
    scene.ui.shot(QStringLiteral("making"));
    QTRY_COMPARE_WITH_TIMEOUT(title->property("text").toString(),
                              QStringLiteral("Thumbnail cache ready"), 10000);
    QVERIFY(count->property("text").toString().startsWith("60 of 60"));
    QTRY_COMPARE(bar->width(), bar->parentItem()->width());
    QQuickItem* button = scene.find("thumbCacheButton");
    QVERIFY(button);
    QTRY_COMPARE(button->property("text").toString(), QStringLiteral("Close"));
    scene.ui.tap(button);
    QTRY_VERIFY(!dialog->property("visible").toBool());
  }

  // Nothing but Stop gets out of it while it works: not a tap beside it, nor
  // Escape (Android's Back).
  void onlyStopGetsOutOfTheCache() {
    Scene scene;
    owl::media::thumbs::thumbsMissing() = files(5000);
    QVERIFY(scene.open());
    scene.ui.tap(scene.find("createThumbCache"));
    QObject* dialog = scene.dialog();
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("opened").toBool());
    const QQuickItem* count = scene.find("thumbCacheCount");
    QTRY_VERIFY(count->property("text").toString().contains("of 5000"));
    QTest::mouseClick(&scene.ui.view(), Qt::LeftButton, {}, QPoint(4, 4));
    QTest::keyClick(&scene.ui.view(), Qt::Key_Escape);
    QTest::qWait(300);
    QVERIFY(dialog->property("opened").toBool());
    QQuickItem* button = scene.find("thumbCacheButton");
    QCOMPARE(button->property("text").toString(), QStringLiteral("Stop"));
    scene.ui.tap(button);
    const QQuickItem* title = scene.find("thumbCacheTitle");
    QTRY_COMPARE(title->property("text").toString(), QStringLiteral("Stopped"));
    scene.ui.shot(QStringLiteral("stopped"));
    scene.ui.tap(button);
    QTRY_VERIFY(!dialog->property("visible").toBool());
  }

  // Redo asks ThumbService once and says so, then is ready again.
  void redoAsksTheServiceOnce() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* redo = scene.find("redoThumbs");
    QVERIFY(redo);
    QCOMPARE(redo->property("text").toString(),
             QStringLiteral("Redo thumbnails"));
    QSignalSpy told(&scene.thumbs,
                    &owl::media::thumbs::ThumbService::factsChanged);
    // The files' facts, tags and folders again too (the user, 2026-12-24:
    // "refazer a metadata e o fichamento dos arquivos").
    const QString gone = QStringLiteral("/gone/a.mp4");
    scene.db.putFiles({{gone, {}, {}, {}}});
    QVERIFY(scene.db.file(gone).has_value());
    QSignalSpy filed(&scene.scan, &owl::jobs::TagScan::scanEnded);
    scene.ui.tap(redo);
    QTRY_COMPARE(told.count(), 1);
    QCOMPARE(redo->property("text").toString(), QStringLiteral("Redoing"));
    QTRY_COMPARE(filed.count(), 1);
    QVERIFY(!scene.db.file(gone).has_value());
    // Off while it says so: a second tap asks nothing.
    scene.ui.tap(redo);
    QCOMPARE(told.count(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(redo->property("text").toString(),
                              QStringLiteral("Redo thumbnails"), 3000);
  }
};

QTEST_MAIN(TestUiThumbSettings)
#include "tst_ui_thumbsettings.moc"

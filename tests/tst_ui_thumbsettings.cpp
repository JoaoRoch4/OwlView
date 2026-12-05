// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "thumbservice.h"
#include "uiharness.h"

namespace {

// The settings' thumbnail rows on the tests' ThumbService (stubs/), which
// tells a redo as an empty factsChanged.
struct Scene {
  owl::core::Preferences prefs{
      nullptr};  // The app's singleton, which the rows read.
  owl::media::thumbs::ThumbService
      thumbs;    // instance(), what ThumbLevel.redoAll() reaches.
  UiHarness ui;  // Last: its items go first.

  bool open() {
    return ui.load(QStringLiteral("MediaPlayer"),
                   QStringLiteral("ThumbSettings"), {});
  }

  QQuickItem* find(const char* name) const {
    return ui.find(QString::fromLatin1(name));
  }
};

}  // namespace

// Compress thumbnails and Redo thumbnails (ThumbSettings.qml), as the finger
// uses them.
class TestUiThumbSettings : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // On at first (compressed WebP, since 2026-11-18); the switch turns
  // plain BMP on and WebP back again.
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
    scene.ui.tap(redo);
    QTRY_COMPARE(told.count(), 1);
    QCOMPARE(redo->property("text").toString(),
             QStringLiteral("Thumbnails cleared"));
    // Off while it says so: a second tap asks nothing.
    scene.ui.tap(redo);
    QCOMPARE(told.count(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(redo->property("text").toString(),
                              QStringLiteral("Redo thumbnails"), 3000);
  }
};

QTEST_MAIN(TestUiThumbSettings)
#include "tst_ui_thumbsettings.moc"

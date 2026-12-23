// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QPointF>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "uiharness.h"
#include "uisounds.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

using owl::presentation::ui::UiSounds;

// A plain button, one that opens a place (as UiMain reports it, a moment
// later), one switched off, and a tap that is no button's.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtQuick.Controls.Material\n"
    "import io.qt.filenameprovider\n"
    "Column {\n"
    "    width: 360\n"
    "    height: 400\n"
    "    Button { objectName: \"plain\"; width: 200; height: 60 }\n"
    "    Button {\n"
    "        objectName: \"opens\"; width: 200; height: 60\n"
    "        onClicked: Qt.callLater(UiSounds.advance)\n"
    "    }\n"
    "    Button {\n"
    "        objectName: \"closes\"; width: 200; height: 60\n"
    "        onClicked: Qt.callLater(UiSounds.goBack)\n"
    "    }\n"
    "    Button {\n"
    "        objectName: \"off\"; width: 200; height: 60; enabled: false\n"
    "    }\n"
    "    Item {\n"
    "        objectName: \"tile\"; width: 200; height: 60\n"
    "        TapHandler { }\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  UiHarness ui;
  UiSounds* sounds = nullptr;

  bool open() {
    QQuickItem* root = ui.loadInline(kScene, {});
    if (!root) return false;
    sounds = qmlEngine(root)->singletonInstance<UiSounds*>(
        "io.qt.filenameprovider", "UiSounds");
    if (!sounds) return false;
    sounds->watch(root->window());
    return true;
  }
  void tap(const QString& name) { ui.tap(ui.find(name)); }
};

}  // namespace

// The buttons' click (the user, 2026-12-23: "Esse para um clique").
class TestUiSounds : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // One click a tap, however often the button is touched.
  void aButtonClicks() {
    Scene scene;
    QVERIFY(scene.open());
    QSignalSpy clicked(scene.sounds, &UiSounds::clicked);
    for (int taps = 1; taps <= 3; ++taps) {
      scene.tap(QStringLiteral("plain"));
      QTRY_COMPARE(clicked.count(), taps);
    }
  }

  // A button that opens a place: the step forward's sound, alone.
  void aStepForwardTakesTheClicksPlace() {
    Scene scene;
    QVERIFY(scene.open());
    QSignalSpy clicked(scene.sounds, &UiSounds::clicked);
    QSignalSpy advanced(scene.sounds, &UiSounds::advanced);
    scene.tap(QStringLiteral("opens"));
    QTRY_COMPARE(advanced.count(), 1);
    // The next click sounds: nothing of the first one was left waiting.
    scene.tap(QStringLiteral("plain"));
    QTRY_COMPARE(clicked.count(), 1);
    QCOMPARE(advanced.count(), 1);
  }

  // So does the sound of going back.
  void aStepBackTakesItToo() {
    Scene scene;
    QVERIFY(scene.open());
    QSignalSpy clicked(scene.sounds, &UiSounds::clicked);
    QSignalSpy back(scene.sounds, &UiSounds::wentBack);
    scene.tap(QStringLiteral("closes"));
    QTRY_COMPARE(back.count(), 1);
    scene.tap(QStringLiteral("plain"));
    QTRY_COMPARE(clicked.count(), 1);
    QCOMPARE(back.count(), 1);
  }

  // Dragged off, switched off, or no button at all: no click.
  void onlyAClickSounds() {
    Scene scene;
    QVERIFY(scene.open());
    QSignalSpy clicked(scene.sounds, &UiSounds::clicked);
    scene.ui.drag(scene.ui.find(QStringLiteral("plain")), QPointF(0, 300));
    scene.tap(QStringLiteral("off"));
    scene.tap(QStringLiteral("tile"));
    scene.tap(QStringLiteral("plain"));
    QTRY_COMPARE(clicked.count(), 1);
  }

  void theSwitchSilencesBoth() {
    Scene scene;
    QVERIFY(scene.open());
    scene.prefs.setUiSounds(false);
    QSignalSpy clicked(scene.sounds, &UiSounds::clicked);
    QSignalSpy advanced(scene.sounds, &UiSounds::advanced);
    scene.tap(QStringLiteral("plain"));
    scene.tap(QStringLiteral("opens"));
    QTest::qWait(UiSounds::kClickWaitMs * 3);
    QCOMPARE(clicked.count(), 0);
    QCOMPARE(advanced.count(), 0);
  }
};

QTEST_MAIN(TestUiSounds)
#include "tst_ui_sounds.moc"

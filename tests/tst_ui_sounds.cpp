// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QList>
#include <QPointF>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>
#include <algorithm>

#include "preferences.h"
#include "uiharness.h"
#include "uisounds.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

using owl::presentation::ui::UiSounds;

// How many times each situation sounded.
class Heard {
 public:
  explicit Heard(UiSounds* sounds) : played_(sounds, &UiSounds::played) {}
  int count(UiSounds::Situation situation) const {
    return static_cast<int>(std::ranges::count(
        played_, situation, [](const QList<QVariant>& arguments) {
          return arguments.constFirst().value<UiSounds::Situation>();
        }));
  }

 private:
  QSignalSpy played_;
};

// A plain button, one that opens a place (as UiMain reports it, a moment
// later), one switched off, and a tap that is no button's.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtQuick.Controls.Material\n"
    "import io.qt.filenameprovider\n"
    "Column {\n"
    "    width: 360\n"
    "    height: 600\n"
    "    Button { objectName: \"plain\"; width: 200; height: 60 }\n"
    "    Button {\n"
    "        objectName: \"opens\"; width: 200; height: 60\n"
    "        onClicked: Qt.callLater(() => UiSounds.play(UiSounds.Advance))\n"
    "    }\n"
    "    Button {\n"
    "        objectName: \"closes\"; width: 200; height: 60\n"
    "        onClicked: Qt.callLater(() => UiSounds.play(UiSounds.Back))\n"
    "    }\n"
    "    Button {\n"
    "        objectName: \"atonce\"; width: 200; height: 60\n"
    "        onClicked: UiSounds.play(UiSounds.Back)\n"
    "    }\n"
    "    Button {\n"
    "        objectName: \"switch\"; width: 200; height: 60\n"
    "        onClicked: UiSounds.play(UiSounds.SwitchOn)\n"
    "    }\n"
    "    Button {\n"
    "        objectName: \"menu\"; width: 200; height: 60\n"
    "        DrawMenu { id: draw }\n"
    "        onClicked: draw.open = !draw.open\n"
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
    const Heard heard(scene.sounds);
    for (int taps = 1; taps <= 3; ++taps) {
      scene.tap(QStringLiteral("plain"));
      QTRY_COMPARE(heard.count(UiSounds::Click), taps);
    }
  }

  // A button that opens a place: the step forward's sound, alone.
  void aStepForwardTakesTheClicksPlace() {
    Scene scene;
    QVERIFY(scene.open());
    const Heard heard(scene.sounds);
    scene.tap(QStringLiteral("opens"));
    QTRY_COMPARE(heard.count(UiSounds::Advance), 1);
    // The next click sounds: nothing of the first one was left waiting.
    scene.tap(QStringLiteral("plain"));
    QTRY_COMPARE(heard.count(UiSounds::Click), 1);
    QCOMPARE(heard.count(UiSounds::Advance), 1);
  }

  // So does the sound of going back.
  void aStepBackTakesItToo() {
    Scene scene;
    QVERIFY(scene.open());
    const Heard heard(scene.sounds);
    scene.tap(QStringLiteral("closes"));
    QTRY_COMPARE(heard.count(UiSounds::Back), 1);
    scene.tap(QStringLiteral("plain"));
    QTRY_COMPARE(heard.count(UiSounds::Click), 1);
    QCOMPARE(heard.count(UiSounds::Back), 1);
  }

  // Dragged off, switched off, or no button at all: no click.
  void onlyAClickSounds() {
    Scene scene;
    QVERIFY(scene.open());
    const Heard heard(scene.sounds);
    scene.ui.drag(scene.ui.find(QStringLiteral("plain")), QPointF(0, 500));
    scene.tap(QStringLiteral("off"));
    scene.tap(QStringLiteral("tile"));
    scene.tap(QStringLiteral("plain"));
    QTRY_COMPARE(heard.count(UiSounds::Click), 1);
  }

  // What the tap did sounded before the button's own click was heard of (a
  // QML handler runs first): still alone.
  void aSoundAtOnceTakesItToo() {
    Scene scene;
    QVERIFY(scene.open());
    const Heard heard(scene.sounds);
    scene.tap(QStringLiteral("atonce"));
    QCOMPARE(heard.count(UiSounds::Back), 1);
    QTest::qWait(UiSounds::kWaitMs * 3);
    QCOMPARE(heard.count(UiSounds::Click), 0);
  }

  // A situation whose folder is empty leaves the click its place.
  void anEmptyFolderIsSilent() {
    Scene scene;
    QVERIFY(scene.open());
    const Heard heard(scene.sounds);
    const owl::presentation::sounds::Sounds files;
    const bool has = files.has(owl::presentation::sounds::Sound::kSwitchOn);
    scene.tap(QStringLiteral("switch"));
    QTRY_COMPARE(heard.count(UiSounds::Click) + heard.count(UiSounds::SwitchOn),
                 1);
    QCOMPARE(heard.count(UiSounds::SwitchOn), has ? 1 : 0);
  }

  // A button that opens a menu: the menu's sound, or its click while the
  // menus have none; the one that closes it only clicks.
  void aMenuTakesTheClicksPlace() {
    Scene scene;
    QVERIFY(scene.open());
    const Heard heard(scene.sounds);
    const owl::presentation::sounds::Sounds files;
    const int menus =
        files.has(owl::presentation::sounds::Sound::kMenu) ? 1 : 0;
    scene.tap(QStringLiteral("menu"));
    QTRY_COMPARE(heard.count(UiSounds::Menu) + heard.count(UiSounds::Click), 1);
    QCOMPARE(heard.count(UiSounds::Menu), menus);
    scene.tap(QStringLiteral("menu"));
    QTRY_COMPARE(heard.count(UiSounds::Click), 2 - menus);
    QCOMPARE(heard.count(UiSounds::Menu), menus);
  }

  void theSwitchSilencesBoth() {
    Scene scene;
    QVERIFY(scene.open());
    const Heard heard(scene.sounds);
    scene.prefs.setUiSounds(false);
    scene.tap(QStringLiteral("plain"));
    scene.tap(QStringLiteral("opens"));
    QTest::qWait(UiSounds::kWaitMs * 3);
    QCOMPARE(heard.count(UiSounds::Click), 0);
    QCOMPARE(heard.count(UiSounds::Advance), 0);
  }

  // Privacy mode (the user, 2026-12-27: "não pode ter áudio nesse modo"):
  // no sound with the sounds' own switch on; off, they come back.
  void privacyModeSilencesThem() {
    Scene scene;
    QVERIFY(scene.open());
    const Heard heard(scene.sounds);
    QVERIFY(scene.prefs.uiSounds());
    scene.prefs.setBlurThumbs(true);
    scene.tap(QStringLiteral("plain"));
    scene.tap(QStringLiteral("opens"));
    QTest::qWait(UiSounds::kWaitMs * 3);
    QCOMPARE(heard.count(UiSounds::Click), 0);
    QCOMPARE(heard.count(UiSounds::Advance), 0);
    scene.prefs.setBlurThumbs(false);
    QVERIFY(!scene.prefs.blurThumbs());
    scene.tap(QStringLiteral("plain"));
    QTRY_COMPARE(heard.count(UiSounds::Click), 1);
  }
};

QTEST_MAIN(TestUiSounds)
#include "tst_ui_sounds.moc"

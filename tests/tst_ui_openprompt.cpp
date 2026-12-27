// SPDX-License-Identifier: BSD-3-Clause
// The empty player's "Click here to open media file" (OpenPrompt), under Home
// and alone, as UiMain lays it.

#include <QByteArray>
#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT class.

namespace {

// Home stands for its tile in the middle, tapped by a TapHandler as the real
// ones are (HomeTile, HomeMasonryTile, HomeLine).
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "Item {\n"
    "    id: root\n"
    "    property bool home: true\n"
    "    property bool empty: true\n"
    "    signal prompted()\n"
    "    signal opened()\n"
    "    width: 360\n"
    "    height: 802\n"
    "    OpenPrompt {\n"
    "        objectName: \"prompt\"\n"
    "        anchors.centerIn: parent\n"
    "        offered: root.empty\n"
    "        covered: root.home\n"
    "        onChosen: root.prompted()\n"
    "    }\n"
    "    Rectangle {\n"
    "        objectName: \"tile\"\n"
    "        anchors.fill: parent\n"
    "        visible: root.home\n"
    "        color: \"#202020\"\n"
    "        TapHandler { onTapped: root.opened() }\n"
    "    }\n"
    "}\n";

}  // namespace

class TestUiOpenPrompt : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // A tap on the tile in the middle of Home, nothing played yet, is the
  // tile's alone: the prompt under it took it too, and the file drawer opened
  // over the picture (the user, 2026-12-27: "conserta o toque no meio da
  // Home").
  void homesTapIsHomes() {
    const owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* root = ui.loadInline(kScene, {});
    QVERIFY(root);
    const QSignalSpy prompted(root, SIGNAL(prompted()));
    const QSignalSpy opened(root, SIGNAL(opened()));
    ui.tap(ui.find(QStringLiteral("tile")));
    QTRY_COMPARE(opened.count(), 1);
    QCOMPARE(prompted.count(), 0);
  }

  // Home gone and the player empty, it is there to tap; not once it plays.
  void aloneItAnswers() {
    const owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* root = ui.loadInline(kScene, {});
    QVERIFY(root);
    root->setProperty("home", false);
    QQuickItem* prompt = ui.find(QStringLiteral("prompt"));
    QVERIFY(prompt);
    QTRY_VERIFY(prompt->isVisible());
    const QSignalSpy prompted(root, SIGNAL(prompted()));
    ui.tap(prompt);
    QTRY_COMPARE(prompted.count(), 1);
    root->setProperty("empty", false);
    QVERIFY(!prompt->isVisible());
  }
};

QTEST_MAIN(TestUiOpenPrompt)
#include "tst_ui_openprompt.moc"

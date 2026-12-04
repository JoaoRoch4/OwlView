// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QPointF>
#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The window's edge pulls (EdgePulls.qml, out of UiMain.qml since
// 2026-11-20) over two bare drawers.
const QByteArray kScene =
    "import QtQuick\n"
    "import MediaPlayer\n"
    "Item {\n"
    "    id: scene\n"
    "    width: 360\n"
    "    height: 802\n"
    "    property bool blocked: false\n"
    "    SlidingPanel { id: left }\n"
    "    SlidingPanel { id: right }\n"
    "    EdgePulls {\n"
    "        objectName: \"edges\"\n"
    "        anchors.fill: parent\n"
    "        leftDrawer: left\n"
    "        rightDrawer: right\n"
    "        controlsHidden: true\n"
    "        blocked: scene.blocked\n"
    "    }\n"
    "}\n";

}  // namespace

// The pull up from the bottom brings the hidden controls back; nothing
// pulls while something is open over the player.
class TestUiEdgePulls : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aPullUpBringsTheControls() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* root = ui.loadInline(kScene, {});
    QVERIFY(root);
    QQuickItem* edges = ui.find(QStringLiteral("edges"));
    QQuickItem* band = ui.find(QStringLiteral("pullUpBand"));
    QVERIFY(edges && band);
    QSignalSpy pulled(edges, SIGNAL(pulledUp()));
    ui.drag(band, QPointF(0, -60));
    QTRY_VERIFY(pulled.count() >= 1);
    // Something open over the player: the band takes nothing.
    root->setProperty("blocked", true);
    QVERIFY(!band->isEnabled());
    const int before = pulled.count();
    ui.drag(band, QPointF(0, -60));
    QCOMPARE(pulled.count(), before);
  }
};

QTEST_MAIN(TestUiEdgePulls)
#include "tst_ui_edgepulls.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QElapsedTimer>
#include <QPointF>
#include <QQuickItem>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// Home's top line as HomeScreen wires it: a list that tells IdleHide where
// it is and when it is pulled at its top, and a finger anywhere (RailSwipe's
// passive PointHandler, on top of everything) that holds the count.
const QByteArray kScene =
    "import QtQuick\n"
    "import MediaPlayer\n"
    "Item {\n"
    "    width: 360\n"
    "    height: 802\n"
    "    IdleHide {\n"
    "        id: hide\n"
    "        objectName: \"hide\"\n"
    "        hideAfter: 300\n"
    "        touching: finger.active\n"
    "    }\n"
    "    ListView {\n"
    "        objectName: \"list\"\n"
    "        anchors.fill: parent\n"
    "        model: 100\n"
    "        boundsBehavior: Flickable.DragAndOvershootBounds\n"
    "        delegate: Rectangle { width: 360; height: 80; color: \"#444\" }\n"
    "        onContentYChanged: hide.follow(contentY - originY)\n"
    "        onVerticalOvershootChanged: {\n"
    "            if (verticalOvershoot < -24)\n"
    "                hide.reveal()\n"
    "        }\n"
    "    }\n"
    "    Item {\n"
    "        anchors.fill: parent\n"
    "        PointHandler {\n"
    "            id: finger\n"
    "            target: null\n"
    "        }\n"
    "    }\n"
    "}\n";

struct Scene {
  UiHarness ui;

  bool open() { return ui.loadInline(kScene, {}) != nullptr; }
  QQuickItem* hide() const { return ui.find(QStringLiteral("hide")); }
  QQuickItem* list() const { return ui.find(QStringLiteral("list")); }
  bool hidden() const { return hide()->property("hidden").toBool(); }
  qreal contentY() const { return list()->property("contentY").toReal(); }

  // Scrolled down well past the top, and the finger gone a while: the line
  // has gone.
  bool scrolledDownAndHidden() {
    ui.drag(list(), QPointF(0, -400));
    return QTest::qWaitFor([this] { return hidden() && !moving(); }, 5000);
  }
  bool moving() const { return list()->property("moving").toBool(); }
};

}  // namespace

// Home's top line (AutorTodo, 2026-11-20: "o cabeçalho em cima some e não
// volta mais nem com gesto de descer"): it goes a moment after the finger,
// and a scroll up anywhere in the list brings it back, not only a pull at the
// very top.
class TestUiIdleHide : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aScrollUpBringsItBack() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.scrolledDownAndHidden());
    const qreal down = scene.contentY();
    QVERIFY(down > 200);
    scene.ui.drag(scene.list(), QPointF(0, 150));
    QTRY_VERIFY(!scene.hidden());
    // Still far from the top: it came back by the scroll, not by a pull.
    QVERIFY(scene.contentY() > 48);
    // And it stays while the list stays.
    QElapsedTimer elapsed;
    elapsed.start();
    QTRY_VERIFY(elapsed.elapsed() > 800);
    QVERIFY(!scene.hidden());
  }

  void scrollingDownAgainLetsItGo() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.scrolledDownAndHidden());
    scene.ui.drag(scene.list(), QPointF(0, 150));
    QTRY_VERIFY(!scene.hidden());
    scene.ui.drag(scene.list(), QPointF(0, -300));
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), 5000);
  }

  void aSmallMoveUpLeavesItHidden() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.scrolledDownAndHidden());
    const qreal before = scene.contentY();
    // Less than backAfter (32 px) up: a finger settling, not a scroll back.
    QMetaObject::invokeMethod(scene.hide(), "follow", Q_ARG(double, before));
    QMetaObject::invokeMethod(scene.hide(), "follow",
                              Q_ARG(double, before - 20));
    QElapsedTimer elapsed;
    elapsed.start();
    QTRY_VERIFY(elapsed.elapsed() > 400);
    QVERIFY(scene.hidden());
  }

  void aPullAtTheTopStillBringsItBack() {
    Scene scene;
    QVERIFY(scene.open());
    // A touch at the top starts the count.
    scene.ui.press(scene.list());
    scene.ui.lift();
    QTRY_VERIFY_WITH_TIMEOUT(scene.hidden(), 5000);
    scene.ui.drag(scene.list(), QPointF(0, 200));
    QTRY_VERIFY(!scene.hidden());
  }
};

QTEST_MAIN(TestUiIdleHide)
#include "tst_ui_idlehide.moc"

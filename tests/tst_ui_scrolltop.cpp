// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QQuickItem>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// A long list with Home's top margin (its top line floats there), and a
// button that asks for the top, as a tap on the tab already on show does.
const QByteArray kScene =
    "import QtQuick\n"
    "import MediaPlayer\n"
    "Item {\n"
    "    width: 360\n"
    "    height: 802\n"
    "    ListView {\n"
    "        id: list\n"
    "        objectName: \"list\"\n"
    "        anchors.fill: parent\n"
    "        topMargin: 56\n"
    "        model: 100\n"
    "        delegate: Rectangle { width: 360; height: 80; color: \"#444\" }\n"
    "    }\n"
    "    ScrollTop {\n"
    "        id: scrollTop\n"
    "        view: list\n"
    "    }\n"
    "    Rectangle {\n"
    "        objectName: \"topButton\"\n"
    "        x: 280\n"
    "        y: 740\n"
    "        width: 60\n"
    "        height: 44\n"
    "        TapHandler {\n"
    "            onTapped: scrollTop.run()\n"
    "        }\n"
    "    }\n"
    "}\n";

}  // namespace

// Back to the top (the user's request, 2026-11-20): a tap on the tab
// already on show, on Home's rail and in the drawers, brings its list back,
// smoothly, past its top margin.
class TestUiScrollTop : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theListComesBackToItsTop() {
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    QQuickItem* list = ui.find(QStringLiteral("list"));
    QVERIFY(list);
    list->setProperty("contentY", 3000);
    QTRY_COMPARE(list->property("contentY").toReal(), 3000.0);
    ui.tap(ui.find(QStringLiteral("topButton")));
    QTRY_COMPARE(list->property("contentY").toReal(), -56.0);
    ui.shot(QStringLiteral("top"));
  }
};

QTEST_MAIN(TestUiScrollTop)
#include "tst_ui_scrolltop.moc"

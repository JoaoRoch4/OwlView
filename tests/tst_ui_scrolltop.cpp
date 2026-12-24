// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QMetaObject>
#include <QQuickItem>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// A long list with Home's top margin (its top line floats there), and a
// button that asks for the top, as a tap on the tab already on show does.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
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

// A list as Home's: a line floating over its top (line, its height, comes
// and goes), a scroll bar, and what keeps its top clear of the line.
const QByteArray kUnderALine =
    "import QtQuick\n"
    "import QtQuick.Controls.Material\n"
    "import Ui\n"
    "ListView {\n"
    "    id: list\n"
    "    objectName: \"list\"\n"
    "    property real line: 56\n"
    "    width: 360\n"
    "    height: 802\n"
    "    topMargin: line\n"
    "    model: 100\n"
    "    delegate: Rectangle { width: 360; height: 80; color: \"#444\" }\n"
    "    ScrollBar.vertical: ListScrollBar {}\n"
    "    TopRest { view: list }\n"
    "    ScrollTop { id: scrollTop; view: list }\n"
    "    function toTop(): void { scrollTop.run() }\n"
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

  // The user, 2026-12-24: "Corrige o título escondido na Home". The scroll
  // bar set contentY while the list was being made, so it opened at 0, its
  // first row under the line.
  // A Flickable, as the masonry: a ListView finds its own top.
  void theListOpensClearOfTheLine_data() {
    QTest::addColumn<int>("tall");
    // The bar's position, worked back into a contentY, isn't always the 0
    // it came from: it depends on how tall the content is.
    for (const int tall : {24, 132, 1000, 2743, 8000}) {
      QTest::addRow("%d tall", tall) << tall;
    }
  }
  void theListOpensClearOfTheLine() {
    QFETCH(const int, tall);
    owl::core::Preferences prefs{nullptr};
    UiHarness ui;
    const QQuickItem* list =
        ui.loadInline(QByteArray("import QtQuick\n"
                                 "import QtQuick.Controls.Material\n"
                                 "import Ui\n"
                                 "Flickable {\n"
                                 "    id: list\n"
                                 "    property real line: 56\n"
                                 "    width: 360\n"
                                 "    height: 802\n"
                                 "    topMargin: line\n"
                                 "    ScrollBar.vertical: ListScrollBar {}\n"
                                 "    TopRest { view: list }\n"
                                 "    contentHeight: ") +
                          QByteArray::number(tall) + "\n}\n",
                      {});
    QVERIFY(list);
    QCOMPARE(list->property("contentY").toReal(), -56.0);
    // And stays so once shown and laid out.
    QTest::qWait(50);
    QCOMPARE(list->property("contentY").toReal(), -56.0);
  }

  // The line goes and comes back over a list resting at its top.
  void theLineComesBackOverTheTop() {
    owl::core::Preferences prefs{nullptr};
    UiHarness ui;
    QQuickItem* list = ui.loadInline(kUnderALine, {});
    QVERIFY(list);
    list->setProperty("line", 0);
    QCOMPARE(list->property("contentY").toReal(), 0.0);
    list->setProperty("line", 56);
    QCOMPARE(list->property("contentY").toReal(), -56.0);
    // Scrolled down, the list stays where it is.
    list->setProperty("contentY", 400);
    list->setProperty("line", 0);
    list->setProperty("line", 56);
    QCOMPARE(list->property("contentY").toReal(), 400.0);
  }

  // Back to the top with the line hidden: it comes back on the way, and
  // the top moves with it.
  void theLineComesBackOnTheWay() {
    owl::core::Preferences prefs{nullptr};
    UiHarness ui;
    QQuickItem* list = ui.loadInline(kUnderALine, {});
    QVERIFY(list);
    list->setProperty("contentY", 3000);
    list->setProperty("line", 0);
    QVERIFY(QMetaObject::invokeMethod(list, "toTop"));
    QTRY_VERIFY(list->property("contentY").toReal() < 2900);
    QVERIFY(list->property("contentY").toReal() > 0);
    list->setProperty("line", 56);
    QTRY_COMPARE(list->property("contentY").toReal(), -56.0);
  }
};

QTEST_MAIN(TestUiScrollTop)
#include "tst_ui_scrolltop.moc"

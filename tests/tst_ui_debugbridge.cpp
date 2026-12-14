// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QSignalSpy>
#include <QSizeF>
#include <QString>
#include <QTest>

#include "appcommands.h"
#include "debugbridge.h"
#include "uiharness.h"

namespace {

// A button and a long list, as a screen of the app: 50 rows of 60 under a
// 100-high band.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtQuick.Controls\n"
    "Item {\n"
    "    id: root\n"
    "    width: 360\n"
    "    height: 802\n"
    "    property int taps: 0\n"
    "    Button {\n"
    "        objectName: \"go\"\n"
    "        x: 20\n"
    "        y: 20\n"
    "        width: 120\n"
    "        height: 48\n"
    "        text: \"Go\"\n"
    "        onClicked: root.taps++\n"
    "    }\n"
    "    ListView {\n"
    "        objectName: \"list\"\n"
    "        anchors.fill: parent\n"
    "        anchors.topMargin: 100\n"
    "        model: 50\n"
    "        delegate: Rectangle {\n"
    "            required property int index\n"
    "            width: 360\n"
    "            height: 60\n"
    "            color: index % 2 ? \"gray\" : \"white\"\n"
    "        }\n"
    "    }\n"
    "}\n";

QJsonObject parsed(const QString& text) {
  return QJsonDocument::fromJson(text.toUtf8()).object();
}

// tree()'s item named so; an empty object if none.
QJsonObject itemNamed(const QJsonObject& tree, const QString& name) {
  for (const QJsonValue& item : tree.value(QStringLiteral("items")).toArray()) {
    if (item.toObject().value(QStringLiteral("objectName")).toString() ==
        name) {
      return item.toObject();
    }
  }
  return {};
}

struct Scene {
  UiHarness ui;
  owl::core::commands::AppCommands commands;
  owl::connection::bridge::DebugBridge bridge;
  QQuickItem* root = nullptr;

  bool open() {
    root = ui.loadInline(kScene, {});
    bridge.setWindow(&ui.view());
    commands.setWindow(&ui.view());
    bridge.setCommands(&commands);
    return root != nullptr;
  }
  QQuickItem* list() const { return ui.find(QStringLiteral("list")); }
};

}  // namespace

// A C++ item in a namespace, as the app's own are in owl::.
namespace elsewhere {
class Marker : public QQuickItem {
  Q_OBJECT

 public:
  using QQuickItem::QQuickItem;
};
}  // namespace elsewhere

// The debug app's DebugBridge (the debug bridge's /debug/*, docs/superpowers/
// specs/2026-11-18-ponte-de-debug-design.md): the items on screen read, and a
// tap, a drag and the app's commands acting on them, as a finger would.
class TestUiDebugBridge : public QObject {
  Q_OBJECT

 private slots:
  // The button is among the visible items, with its place on screen.
  void theTreeHasTheButton() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(owl::connection::bridge::DebugBridge::available());
    const QJsonObject tree = parsed(scene.bridge.tree());
    QCOMPARE(tree.value(QStringLiteral("truncated")).toBool(true), false);
    const QJsonObject go = itemNamed(tree, QStringLiteral("go"));
    QVERIFY2(!go.isEmpty(), qPrintable(scene.bridge.tree().left(400)));
    QCOMPARE(go.value(QStringLiteral("x")).toDouble(), 20.0);
    QCOMPARE(go.value(QStringLiteral("w")).toDouble(), 120.0);
    QCOMPARE(go.value(QStringLiteral("text")).toString(), QStringLiteral("Go"));
  }

  // A C++ item's type is its class's own name, without the namespace
  // ("Marker" of elsewhere::Marker), as before the app's classes were in
  // owl::.
  void aClassInANamespaceShowsItsOwnName() {
    Scene scene;
    QVERIFY(scene.open());
    auto* marker = new elsewhere::Marker(scene.root);  // Goes with root.
    marker->setObjectName(QStringLiteral("marker"));
    marker->setSize(QSizeF(40, 40));
    const QJsonObject item =
        itemNamed(parsed(scene.bridge.tree()), QStringLiteral("marker"));
    QVERIFY2(!item.isEmpty(), qPrintable(scene.bridge.tree().left(400)));
    QCOMPARE(item.value(QStringLiteral("type")).toString(),
             QStringLiteral("Marker"));
  }

  // A tap at the button's center (find) clicks it.
  void aTapClicksTheButton() {
    Scene scene;
    QVERIFY(scene.open());
    const QJsonObject place = parsed(scene.bridge.find(QStringLiteral("go")));
    const double x = place.value(QStringLiteral("x")).toDouble();
    const double y = place.value(QStringLiteral("y")).toDouble();
    QCOMPARE(x, 80.0);
    QCOMPARE(y, 44.0);
    const QJsonObject tap =
        parsed(scene.bridge.gesture(QStringLiteral("tap"), x, y, x, y, 0));
    QVERIFY(tap.value(QStringLiteral("endsInMs")).toInt(-1) >= 0);
    QTRY_COMPARE(scene.root->property("taps").toInt(), 1);
    QVERIFY(parsed(scene.bridge.find(QStringLiteral("nothing")))
                .value(QStringLiteral("missing"))
                .toBool());
  }

  // A drag up scrolls the list down; another gesture meanwhile is refused.
  void aDragScrollsTheList() {
    Scene scene;
    QVERIFY(scene.open());
    QCOMPARE(scene.list()->property("contentY").toReal(), 0.0);
    const QJsonObject drag = parsed(
        scene.bridge.gesture(QStringLiteral("drag"), 180, 700, 180, 300, 400));
    QCOMPARE(drag.value(QStringLiteral("endsInMs")).toInt(), 400);
    QVERIFY(
        parsed(scene.bridge.gesture(QStringLiteral("tap"), 10, 10, 10, 10, 0))
            .value(QStringLiteral("busy"))
            .toBool());
    QTRY_VERIFY(scene.list()->property("contentY").toReal() > 200);
  }

  // A slow drag moves the list by about its length: the events carry the
  // drag's own times, so the list sees a finger at 200 px/s, not a fling
  // (QTest's clock gave each event 1 ms: the list flew off, 2026-11-19).
  void aSlowDragIsNoFling() {
    Scene scene;
    QVERIFY(scene.open());
    scene.bridge.gesture(QStringLiteral("drag"), 180, 600, 180, 400, 1000);
    QTest::qWait(1100);
    QTRY_VERIFY(!scene.list()->property("moving").toBool());
    const qreal moved = scene.list()->property("contentY").toReal();
    QVERIFY2(moved > 150 && moved < 400, qPrintable(QString::number(moved)));
  }

  // Coordinates far off the window don't make millions of steps: the call
  // returns at once, and the gesture ends in its time.
  void farCoordinatesStayCheap() {
    Scene scene;
    QVERIFY(scene.open());
    QElapsedTimer took;
    took.start();
    const QJsonObject drag = parsed(
        scene.bridge.gesture(QStringLiteral("drag"), 0, 0, 1e9, 1e12, 200));
    QVERIFY2(took.elapsed() < 500, qPrintable(QString::number(took.elapsed())));
    QCOMPARE(drag.value(QStringLiteral("endsInMs")).toInt(), 200);
    // Free again: a tap starts. Kept once true, as QTRY_ evaluates the
    // expression again after it holds, and a second tap would find the
    // first one running.
    bool started = false;
    QTRY_VERIFY_WITH_TIMEOUT(
        started = started || !parsed(scene.bridge.gesture(QStringLiteral("tap"),
                                                          1, 1, 1, 1, 0))
                                  .value(QStringLiteral("busy"))
                                  .toBool(),
        2000);
  }

  // scrollTo shows the 40th row; home and drawer go to Main.qml as the
  // app's commands' signals.
  void commands() {
    Scene scene;
    QVERIFY(scene.open());
    const QJsonObject done = parsed(scene.bridge.command(
        QStringLiteral("scrollTo"),
        QStringLiteral("{\"objectName\":\"list\",\"index\":40}")));
    QVERIFY2(done.value(QStringLiteral("done")).toBool(),
             qPrintable(QJsonDocument(done).toJson()));
    QTRY_VERIFY(scene.list()->property("contentY").toReal() >= 40 * 60 - 702);
    QSignalSpy home(&scene.commands,
                    &owl::core::commands::AppCommands::homeRequested);
    QSignalSpy drawer(&scene.commands,
                      &owl::core::commands::AppCommands::drawerRequested);
    scene.bridge.command(QStringLiteral("home"),
                         QStringLiteral("{\"tab\":\"folders\"}"));
    scene.bridge.command(QStringLiteral("drawer"),
                         QStringLiteral("{\"which\":\"playlist\"}"));
    QCOMPARE(home.count(), 1);
    QCOMPARE(home.at(0).at(0).toString(), QStringLiteral("folders"));
    QCOMPARE(drawer.at(0).at(0).toString(), QStringLiteral("playlist"));
    QVERIFY(
        parsed(scene.bridge.command(QStringLiteral("scrollTo"),
                                    QStringLiteral("{\"objectName\":"
                                                   "\"none\",\"index\":1}")))
            .contains(QStringLiteral("error")));
    QVERIFY(parsed(scene.bridge.command(QStringLiteral("nope"),
                                        QStringLiteral("{}")))
                .contains(QStringLiteral("error")));
  }

  // The memory and the log are there.
  void theState() {
    Scene scene;
    QVERIFY(scene.open());
    const QJsonObject state = parsed(scene.bridge.state());
    QVERIFY(state.value(QStringLiteral("memory"))
                .toObject()
                .value(QStringLiteral("rssKb"))
                .toInt() > 0);
    QVERIFY(state.contains(QStringLiteral("thumbs")));
    QVERIFY(state.contains(QStringLiteral("screen")));
    QVERIFY(parsed(scene.bridge.log(0)).contains(QStringLiteral("lines")));
  }

  // A hidden window: no tree and no gestures, with the reason.
  void aHiddenWindowSaysSo() {
    Scene scene;
    QVERIFY(scene.open());
    scene.ui.view().hide();
    QTRY_VERIFY(!scene.ui.view().isExposed());
    QVERIFY(
        parsed(scene.bridge.tree()).value(QStringLiteral("hidden")).toBool());
    QVERIFY(parsed(scene.bridge.gesture(QStringLiteral("tap"), 1, 1, 1, 1, 0))
                .value(QStringLiteral("hidden"))
                .toBool());
  }
};

QTEST_MAIN(TestUiDebugBridge)
#include "tst_ui_debugbridge.moc"

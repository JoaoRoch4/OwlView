// SPDX-License-Identifier: BSD-3-Clause

#include <QJsonArray>
#include <QJsonObject>
#include <QPointF>
#include <QQuickItem>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QTimer>

#include "agentwindow.h"
#include "owl/external/qt/agent/finger.h"

using owl::external::qt::agent::Finger;
using owl::external::qt::agent::Path;
using owl::external::qt::agent::Stroke;

namespace {

// A button of 100x60 at (100, 100) that counts its clicks.
const QByteArray kButton =
    "import QtQuick\n"
    "Item {\n"
    "  MouseArea { objectName: 'button'; x: 100; y: 100; width: 100;"
    " height: 60; property int clicks: 0; onClicked: clicks++ }\n"
    "}\n";

// A list of 100 rows of 64, filling the window.
const QByteArray kList =
    "import QtQuick\n"
    "ListView {\n"
    "  objectName: 'list'; model: 100\n"
    "  delegate: Rectangle { width: ListView.view.width; height: 64;"
    " border.width: 1 }\n"
    "}\n";

// A square whose TapHandler marks a long press after 0.5 s.
const QByteArray kHold =
    "import QtQuick\n"
    "Item {\n"
    "  Rectangle { objectName: 'square'; x: 100; y: 100; width: 100;"
    " height: 100; property bool held: false\n"
    "    TapHandler { longPressThreshold: 0.5;"
    " onLongPressed: parent.held = true } }\n"
    "}\n";

// A square in a Loader, as a list's delegate that gets recycled.
const QByteArray kDoomed =
    "import QtQuick\n"
    "Item {\n"
    "  Loader { objectName: 'loader'; x: 100; y: 100; width: 100;"
    " height: 100\n"
    "    sourceComponent: Rectangle { objectName: 'doomed'\n"
    "      MouseArea { anchors.fill: parent } } }\n"
    "}\n";

const QByteArray kEmpty =
    "import QtQuick\n"
    "Item {}\n";

/** The done() a stroke ended with, waited for. */
QJsonObject waitDone(QSignalSpy& done, int ms = 5000) {
  if (done.isEmpty() && !done.wait(ms)) return {};
  return done.takeFirst().at(0).toJsonObject();
}

}  // namespace

// owl::qt-agent's finger (owl-stl, src/external/qt/agent/finger.cpp): touches
// from a device of its own, in real time, through Qt's window system queue
// (owl-stl's docs/superpowers/plans/2026-12-27-owl-agent.md, Task 5).
class TestAgentFinger : public QObject {
  Q_OBJECT

 private slots:
  void tapHitsAndClicks() {
    AgentWindow window(kButton);
    QVERIFY(window.loaded() && window.exposed());
    Finger finger(window.view());
    QSignalSpy done(&finger, &Finger::done);
    QVERIFY(finger.stroke(Stroke{QPointF(150, 130), QPointF(150, 130)}));
    const QJsonObject result = waitDone(done);
    QCOMPARE(result.value("hit").toObject().value("objectName").toString(),
             QStringLiteral("button"));
    QCOMPARE(result.value("gone").toBool(true), false);
    QCOMPARE(window.item(QStringLiteral("button"))->property("clicks").toInt(),
             1);
  }

  void touchDragScrollsAList() {
    AgentWindow window(kList);
    QVERIFY(window.loaded() && window.exposed());
    Finger finger(window.view());
    QSignalSpy done(&finger, &Finger::done);
    QVERIFY(finger.stroke(Stroke{QPointF(180, 500), QPointF(180, 200), 300}));
    QVERIFY(!waitDone(done).isEmpty());
    QQuickItem* list = window.item(QStringLiteral("list"));
    QTRY_VERIFY_WITH_TIMEOUT(!list->property("moving").toBool(), 10000);
    QVERIFY2(list->property("contentY").toDouble() > 100,
             qPrintable(list->property("contentY").toString()));
  }

  // The spec's hypothesis: QTest's mouse events didn't scroll the strip on
  // the phone. Whatever this one gives is logged, not asserted.
  void mouseDragOnTheSameList() {
    AgentWindow window(kList);
    QVERIFY(window.loaded() && window.exposed());
    Finger finger(window.view());
    QSignalSpy done(&finger, &Finger::done);
    QVERIFY(finger.stroke(Stroke{QPointF(180, 500), QPointF(180, 200), 300},
                          Path::kMouse));
    QVERIFY(!waitDone(done).isEmpty());
    QQuickItem* list = window.item(QStringLiteral("list"));
    QTRY_VERIFY_WITH_TIMEOUT(!list->property("moving").toBool(), 10000);
    qInfo("agent finger: the mouse path's contentY is %s",
          qPrintable(list->property("contentY").toString()));
  }

  void holdIsLong() {
    AgentWindow window(kHold);
    QVERIFY(window.loaded() && window.exposed());
    Finger finger(window.view());
    QSignalSpy done(&finger, &Finger::done);
    QVERIFY(finger.stroke(Stroke{QPointF(150, 150), QPointF(150, 150), 800}));
    QVERIFY(!waitDone(done).isEmpty());
    QVERIFY(window.item(QStringLiteral("square"))->property("held").toBool());
  }

  void busyWhileOne() {
    AgentWindow window(kList);
    Finger finger(window.view());
    QSignalSpy done(&finger, &Finger::done);
    QVERIFY(finger.stroke(Stroke{QPointF(180, 500), QPointF(180, 200), 300}));
    QVERIFY(finger.busy());
    QVERIFY(!finger.stroke(Stroke{QPointF(10, 10), QPointF(10, 10)}));
    QVERIFY(!waitDone(done).isEmpty());
    QVERIFY(!finger.busy());
    QCOMPARE(done.size(), qsizetype{0});
  }

  // A recycled delegate: the item under the finger goes away mid-hold.
  void aTargetDestroyedMidHold() {
    AgentWindow window(kDoomed);
    QVERIFY(window.loaded() && window.exposed());
    QQuickItem* loader = window.item(QStringLiteral("loader"));
    Finger finger(window.view());
    QSignalSpy done(&finger, &Finger::done);
    QVERIFY(finger.stroke(Stroke{QPointF(150, 150), QPointF(150, 150), 800}));
    QTimer::singleShot(100, loader,
                       [loader] { loader->setProperty("active", false); });
    const QJsonObject result = waitDone(done);
    QVERIFY(!result.isEmpty());
    QVERIFY(!result.value("hit").isNull());
    QCOMPARE(result.value("gone").toBool(), true);
  }

  // A floating window made smaller while the finger drags.
  void aResizeMidDragStaysOnTheWindow() {
    AgentWindow window(kEmpty);
    QVERIFY(window.loaded() && window.exposed());
    Finger finger(window.view());
    QSignalSpy done(&finger, &Finger::done);
    QVERIFY(finger.stroke(Stroke{QPointF(100, 100), QPointF(180, 600), 400}));
    QTimer::singleShot(100, window.view(),
                       [&window] { window.view()->resize(200, 300); });
    const QJsonObject result = waitDone(done);
    QVERIFY(!result.isEmpty());
    const QJsonArray to = result.value("to").toArray();
    QVERIFY2(to.size() == 2 && to.at(0).toDouble() < 200 &&
                 to.at(1).toDouble() < 300,
             qPrintable(QString::number(to.at(0).toDouble()) + u',' +
                        QString::number(to.at(1).toDouble())));
  }
};

QTEST_MAIN(TestAgentFinger)
#include "tst_agentfinger.moc"

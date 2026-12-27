// SPDX-License-Identifier: BSD-3-Clause

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointF>
#include <QQuickItem>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QTimer>
#include <optional>

#include "agentwindow.h"
#include "owl/external/qt/agent/finger.h"
#include "owl/external/qt/agent/settle.h"

using owl::external::qt::agent::Finger;
using owl::external::qt::agent::scrollStroke;
using owl::external::qt::agent::Settle;
using owl::external::qt::agent::Stroke;

namespace {

const QByteArray kStatic =
    "import QtQuick\n"
    "Item { Rectangle { objectName: 'target'; x: 200; y: 200; width: 50;"
    " height: 50 } }\n";

const QByteArray kList =
    "import QtQuick\n"
    "ListView {\n"
    "  objectName: 'list'; model: 200\n"
    "  delegate: Rectangle { width: ListView.view.width; height: 64;"
    " border.width: 1 }\n"
    "}\n";

// A square that spins forever beside a static target.
const QByteArray kSpinner =
    "import QtQuick\n"
    "Item {\n"
    "  Rectangle { width: 50; height: 50\n"
    "    RotationAnimator on rotation { from: 0; to: 360; duration: 1000;"
    " loops: Animation.Infinite } }\n"
    "  Rectangle { objectName: 'target'; x: 200; y: 200; width: 50;"
    " height: 50 }\n"
    "}\n";

// A target that moves every frame, forever.
const QByteArray kRunner =
    "import QtQuick\n"
    "Item {\n"
    "  Rectangle { objectName: 'target'; y: 200; width: 50; height: 50\n"
    "    NumberAnimation on x { from: 0; to: 300; duration: 500;"
    " loops: Animation.Infinite } }\n"
    "}\n";

QJsonObject waitSettled(QSignalSpy& settled, int ms = 12000) {
  if (settled.isEmpty() && !settled.wait(ms)) return {};
  return settled.takeFirst().at(0).toJsonObject();
}

/** Flicks the list from the middle of its content. */
void flickFromTheMiddle(QQuickItem* list) {
  list->setProperty("contentY", 4000);
  QMetaObject::invokeMethod(list, "flick", Q_ARG(qreal, 0),
                            Q_ARG(qreal, -4000));
}

}  // namespace

// owl::qt-agent's settling (owl-stl, src/external/qt/agent/settle.cpp): an
// action's reply waits for the screen to stop moving, judged by geometry
// (owl-stl's docs/superpowers/plans/2026-12-27-owl-agent.md, Task 6).
class TestAgentSettle : public QObject {
  Q_OBJECT

 private slots:
  void aStillScreenSettles() {
    AgentWindow window(kStatic);
    QVERIFY(window.loaded() && window.exposed());
    Settle settle(window.view());
    QSignalSpy settled(&settle, &Settle::settled);
    settle.watch(window.item(QStringLiteral("target")), 10000);
    const QJsonObject result = waitSettled(settled);
    QVERIFY2(result.contains("settledInMs"),
             qPrintable(QString::fromUtf8(QJsonDocument(result).toJson())));
    QVERIFY(result.value("settledInMs").toInt() < 500);
    QCOMPARE(result.value("after").toObject().value("objectName").toString(),
             QStringLiteral("target"));
  }

  void aFlickKeepsItWaiting() {
    AgentWindow window(kList);
    QVERIFY(window.loaded() && window.exposed());
    QQuickItem* list = window.item(QStringLiteral("list"));
    Settle settle(window.view());
    bool moving_then = true;
    double content_then = -1;
    QJsonObject result;
    connect(&settle, &Settle::settled, this, [&](const QJsonObject& value) {
      moving_then = list->property("moving").toBool();
      content_then = list->property("contentY").toDouble();
      result = value;
    });
    flickFromTheMiddle(list);
    QVERIFY(list->property("moving").toBool());
    settle.watch(list, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!result.isEmpty(), 12000);
    QVERIFY(result.contains("settledInMs"));
    QVERIFY(!moving_then);
    QCOMPARE(result.value("after").toObject().value("contentY").toDouble(),
             content_then);
  }

  void aLoopingAnimationElsewhereDoesNotHoldIt() {
    AgentWindow window(kSpinner);
    QVERIFY(window.loaded() && window.exposed());
    Settle settle(window.view());
    QSignalSpy settled(&settle, &Settle::settled);
    settle.watch(window.item(QStringLiteral("target")), 10000);
    const QJsonObject result = waitSettled(settled);
    QVERIFY(result.contains("settledInMs"));
    QVERIFY(result.value("settledInMs").toInt() < 1000);
  }

  void theTimeout() {
    AgentWindow window(kRunner);
    QVERIFY(window.loaded() && window.exposed());
    Settle settle(window.view());
    QSignalSpy settled(&settle, &Settle::settled);
    QElapsedTimer clock;
    clock.start();
    settle.watch(window.item(QStringLiteral("target")), 300);
    const QJsonObject result = waitSettled(settled);
    const qint64 took = clock.elapsed();
    QCOMPARE(result.value("timedOut").toBool(), true);
    QVERIFY2(took >= 300 && took < 1000, qPrintable(QString::number(took)));
  }

  // The app went to the background mid-wait: no frame will ever come.
  void aHiddenWindowEndsTheWait() {
    AgentWindow window(kList);
    QVERIFY(window.loaded() && window.exposed());
    flickFromTheMiddle(window.item(QStringLiteral("list")));
    Settle settle(window.view());
    QSignalSpy settled(&settle, &Settle::settled);
    QElapsedTimer clock;
    clock.start();
    settle.watch(nullptr, 10000);
    QTimer::singleShot(50, window.view(), [&window] { window.view()->hide(); });
    const QJsonObject result = waitSettled(settled);
    QCOMPARE(result.value("hidden").toBool(), true);
    QVERIFY2(clock.elapsed() < 1000,
             qPrintable(QString::number(clock.elapsed())));
  }

  void scrollStrokeOfAPage() {
    AgentWindow window(kList);
    QVERIFY(window.loaded() && window.exposed());
    QQuickItem* list = window.item(QStringLiteral("list"));
    const std::optional<Stroke> stroke = scrollStroke(list, 0.5, 0, false);
    QVERIFY(stroke.has_value());
    QCOMPARE(stroke->from, QPointF(180, 480));
    QCOMPARE(stroke->to, QPointF(180, 160));

    Finger finger(window.view());
    QSignalSpy done(&finger, &Finger::done);
    QVERIFY(finger.stroke(*stroke));
    QVERIFY(done.wait(5000));
    Settle settle(window.view());
    QSignalSpy settled(&settle, &Settle::settled);
    settle.watch(list, 10000);
    QVERIFY(!waitSettled(settled).isEmpty());
    const double moved = list->property("contentY").toDouble();
    QVERIFY2(moved > 280 && moved < 360, qPrintable(QString::number(moved)));
  }

  void scrollStrokeOutsideAFlickable() {
    AgentWindow window(kStatic);
    QVERIFY(!scrollStroke(window.item(QStringLiteral("target")), 1, 0, false)
                 .has_value());
  }
};

QTEST_MAIN(TestAgentSettle)
#include "tst_agentsettle.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QPoint>
#include <QPointF>
#include <QPointingDevice>
#include <QSignalSpy>
#include <QTest>

#include "agentwindow.h"
#include "owl/external/qt/agent/alarm.h"
#include "owl/external/qt/agent/finger.h"

using owl::external::qt::agent::Alarm;
using owl::external::qt::agent::Finger;
using owl::external::qt::agent::kMaxLeaseMs;
using owl::external::qt::agent::Stroke;

namespace {

const QByteArray kButton =
    "import QtQuick\n"
    "Item {\n"
    "  MouseArea { x: 100; y: 100; width: 100; height: 60 }\n"
    "}\n";

const QPoint kInside(150, 130);

/** A tap from another touch screen than the finger's: a person's. */
void tapFrom(QQuickView* view, QPointingDevice* device) {
  QTest::touchEvent(view, device).press(0, kInside, view);
  QTest::touchEvent(view, device).release(0, kInside, view);
}

}  // namespace

// owl::qt-agent's alarm (owl-stl, src/external/qt/agent/alarm.cpp): a real
// finger on the window, told apart from the agent's by its device
// (owl-stl's docs/superpowers/plans/2026-12-27-owl-agent.md, Task 7).
class TestAgentAlarm : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { other_ = QTest::createTouchDevice(); }

  void ourFingerIsNotReal() {
    AgentWindow window(kButton);
    QVERIFY(window.loaded() && window.exposed());
    Finger finger(window.view());
    Alarm alarm(window.view(), finger.device());
    const qint64 mark = alarm.mark();
    QSignalSpy done(&finger, &Finger::done);
    QVERIFY(finger.stroke(Stroke{QPointF(kInside), QPointF(kInside)}));
    QVERIFY(done.wait(5000));
    QVERIFY(!alarm.touchedSince(mark));
    QCOMPARE(alarm.lastRealMsAgo(), qint64{-1});
  }

  void anotherDeviceIsReal() {
    AgentWindow window(kButton);
    QVERIFY(window.loaded() && window.exposed());
    Finger finger(window.view());
    Alarm alarm(window.view(), finger.device());
    const qint64 mark = alarm.mark();
    QVERIFY(!alarm.touchedSince(mark));
    tapFrom(window.view(), other_);
    QVERIFY(alarm.touchedSince(mark));
    QVERIFY(alarm.lastRealMsAgo() >= 0);
  }

  void aRealMouseIsReal() {
    AgentWindow window(kButton);
    QVERIFY(window.loaded() && window.exposed());
    Finger finger(window.view());
    Alarm alarm(window.view(), finger.device());
    const qint64 mark = alarm.mark();
    QVERIFY(!alarm.touchedSince(mark));
    QTest::mouseClick(window.view(), Qt::LeftButton, {}, kInside);
    QVERIFY(alarm.touchedSince(mark));
  }

  void aLeaseSilencesIt() {
    AgentWindow window(kButton);
    QVERIFY(window.loaded() && window.exposed());
    Finger finger(window.view());
    Alarm alarm(window.view(), finger.device());
    const qint64 mark = alarm.mark();
    alarm.lease(500);
    tapFrom(window.view(), other_);
    QVERIFY(!alarm.touchedSince(mark));
    QTest::qWait(600);
    const qint64 after = alarm.mark();
    tapFrom(window.view(), other_);
    QVERIFY(alarm.touchedSince(after));
  }

  void aLeaseIsCapped() {
    AgentWindow window(kButton);
    Finger finger(window.view());
    Alarm alarm(window.view(), finger.device());
    alarm.lease(60000);
    const qint64 left = alarm.leaseEndsAt() - alarm.mark();
    QVERIFY2(left > 0 && left <= kMaxLeaseMs,
             qPrintable(QString::number(left)));
  }

 private:
  QPointingDevice* other_ = nullptr;
};

QTEST_MAIN(TestAgentAlarm)
#include "tst_agentalarm.moc"

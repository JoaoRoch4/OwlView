// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "preferences.h"
#include "uiharness.h"

// The player's top corner (TopCorner.qml, out of Main.qml since
// 2026-11-20): right to left the X, the gear and the info card, each tap
// its own signal, and the card on show lit.
class TestUiTopCorner : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void eachButtonSaysWhatItIs() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* corner =
        ui.load(QStringLiteral("Ui"), QStringLiteral("TopCorner"), {});
    QVERIFY(corner);
    QQuickItem* close = ui.find(QStringLiteral("cornerClose"));
    QQuickItem* settings = ui.find(QStringLiteral("cornerSettings"));
    QQuickItem* info = ui.find(QStringLiteral("cornerInfo"));
    QVERIFY(close && settings && info);
    // Right to left: the X at the right end.
    QVERIFY(close->x() > settings->x());
    QVERIFY(settings->x() > info->x());
    QSignalSpy closed(corner, SIGNAL(closeTapped()));
    QSignalSpy set(corner, SIGNAL(settingsTapped()));
    QSignalSpy told(corner, SIGNAL(infoTapped()));
    ui.tap(close);
    QTRY_COMPARE(closed.count(), 1);
    ui.tap(settings);
    QTRY_COMPARE(set.count(), 1);
    ui.tap(info);
    QTRY_COMPARE(told.count(), 1);
    QCOMPARE(closed.count() + set.count() + told.count(), 3);
    QVERIFY(!settings->property("active").toBool());
    corner->setProperty("settingsOn", true);
    QVERIFY(settings->property("active").toBool());
    QVERIFY(!info->property("active").toBool());
  }

  // The small window over the other apps, only for what can go to it (the
  // user, 2026-12-24).
  void theSmallWindowsButton() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* corner =
        ui.load(QStringLiteral("Ui"), QStringLiteral("TopCorner"), {});
    QVERIFY(corner);
    QQuickItem* pip = ui.find(QStringLiteral("cornerPip"));
    QVERIFY(pip);
    QVERIFY(!pip->isVisible());
    corner->setProperty("pipOffered", true);
    QTRY_VERIFY(pip->isVisible());
    // The row places it at its next frame, and a tap before that would land
    // where it isn't: its place, a step left of the info card's.
    const QQuickItem* info = ui.find(QStringLiteral("cornerInfo"));
    QVERIFY(info);
    const double step = pip->width() + corner->property("spacing").toDouble();
    QTRY_COMPARE(pip->x(), info->x() - step);
    QSignalSpy tapped(corner, SIGNAL(pipTapped()));
    ui.tap(pip);
    QTRY_COMPARE(tapped.count(), 1);
    ui.shot(QStringLiteral("pip"));
  }

  // The endless scrolling at hand, for a picture or a video: a tap is
  // Settings' own switch, and the button is lit while it is on (the user,
  // 2026-12-24: "coloque um atalho no player pra rolagen infinita").
  void theEndlessScrollingsButton() {
    owl::core::Preferences prefs(nullptr);
    prefs.setSwipePages(true);
    UiHarness ui;
    QQuickItem* corner =
        ui.load(QStringLiteral("Ui"), QStringLiteral("TopCorner"), {});
    QVERIFY(corner);
    QQuickItem* endless = ui.find(QStringLiteral("cornerEndless"));
    QVERIFY(endless);
    QVERIFY(!endless->isVisible());
    corner->setProperty("pipOffered", true);
    corner->setProperty("endlessOffered", true);
    QTRY_VERIFY(endless->isVisible());
    // The leftmost: the others stay where they were.
    const QQuickItem* pip = ui.find(QStringLiteral("cornerPip"));
    QVERIFY(pip);
    const double step =
        endless->width() + corner->property("spacing").toDouble();
    QTRY_COMPARE(endless->x(), pip->x() - step);
    QVERIFY(endless->property("active").toBool());
    QSignalSpy switched(corner, SIGNAL(endlessSwitched(bool)));
    ui.shot(QStringLiteral("endless"));
    ui.tap(endless);
    QTRY_COMPARE(switched.count(), 1);
    QCOMPARE(switched.takeFirst().at(0).toBool(), false);
    QVERIFY(!prefs.swipePages());
    QVERIFY(!endless->property("active").toBool());
    ui.tap(endless);
    QTRY_COMPARE(switched.count(), 1);
    QCOMPARE(switched.takeFirst().at(0).toBool(), true);
    QVERIFY(prefs.swipePages());
    QVERIFY(endless->property("active").toBool());
  }

  // Which way it goes, beside it and only while it is on: a tap turns it, and
  // the arrows are the way it goes now (the user, 2026-12-26: "para ir para
  // vertical ou para horizontal tinha que ter um toggle").
  void theWaysButton() {
    owl::core::Preferences prefs(nullptr);
    prefs.setSwipePages(true);
    prefs.setSwipeSideways(false);
    UiHarness ui;
    QQuickItem* corner =
        ui.load(QStringLiteral("Ui"), QStringLiteral("TopCorner"), {});
    QVERIFY(corner);
    QQuickItem* way = ui.find(QStringLiteral("cornerWay"));
    const QQuickItem* endless = ui.find(QStringLiteral("cornerEndless"));
    QVERIFY(way && endless);
    QVERIFY(!way->isVisible());
    corner->setProperty("endlessOffered", true);
    QTRY_VERIFY(way->isVisible());
    const double step = way->width() + corner->property("spacing").toDouble();
    QTRY_COMPARE(way->x(), endless->x() - step);
    QVERIFY(way->property("source").toString().endsWith(
        QStringLiteral("arrows-vertical.svg")));
    QSignalSpy turned(corner, SIGNAL(wayTurned(bool)));
    ui.shot(QStringLiteral("way"));
    ui.tap(way);
    QTRY_COMPARE(turned.count(), 1);
    QCOMPARE(turned.takeFirst().at(0).toBool(), true);
    QVERIFY(prefs.swipeSideways());
    QVERIFY(way->property("source").toString().endsWith(
        QStringLiteral("arrows-horizontal.svg")));
    ui.tap(way);
    QTRY_COMPARE(turned.count(), 1);
    QVERIFY(!prefs.swipeSideways());
    prefs.setSwipePages(false);
    QTRY_VERIFY(!way->isVisible());
    prefs.setSwipePages(true);
  }
};

QTEST_MAIN(TestUiTopCorner)
#include "tst_ui_topcorner.moc"

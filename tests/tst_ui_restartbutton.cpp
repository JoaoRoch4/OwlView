// SPDX-License-Identifier: BSD-3-Clause

#include <QMetaObject>
#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "uiharness.h"

// Back to the start (RestartButton.qml, out of UiMain.qml since
// 2026-11-20): offered, it shows; a tap asks for the start and hides it;
// left alone, it goes after 4 s.
class TestUiRestartButton : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void offeredTappedAndGone() {
    Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* button = ui.load(QStringLiteral("MediaPlayer"),
                                 QStringLiteral("RestartButton"), {});
    QVERIFY(button);
    QVERIFY(!button->isVisible());
    QVERIFY(QMetaObject::invokeMethod(button, "offer"));
    QVERIFY(button->isVisible());
    QSignalSpy restart(button, SIGNAL(restartTapped()));
    ui.tap(button);
    QTRY_COMPARE(restart.count(), 1);
    QVERIFY(!button->isVisible());
    // Offered again and left alone: gone after its 4 s.
    QVERIFY(QMetaObject::invokeMethod(button, "offer"));
    QVERIFY(button->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!button->isVisible(), 6000);
    QCOMPARE(restart.count(), 1);
  }
};

QTEST_MAIN(TestUiRestartButton)
#include "tst_ui_restartbutton.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QElapsedTimer>
#include <QMetaObject>
#include <QQuickItem>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "uiharness.h"

namespace {

// show(position), as Main.qml calls it on PlayerSession::returnOffered.
void show(QQuickItem* button, double position) {
  // A typed QML function: show(double) to the meta-object.
  QVERIFY(QMetaObject::invokeMethod(button, "show", Q_ARG(double, position)));
}

}  // namespace

// The way back after a video started at its thumbnail's scrub (the user's
// request of 2026-11-18): the play icon turned backwards, a few seconds.
class TestUiReturnButton : public QObject {
  Q_OBJECT

 private slots:
  // Shown with the saved position; a tap goes back there and hides it.
  void aTapGoesBackToTheSavedPosition() {
    UiHarness ui;
    QQuickItem* button =
        ui.load(QStringLiteral("MediaPlayer"), QStringLiteral("ReturnButton"),
                {{QStringLiteral("objectName"), QStringLiteral("back")}});
    QVERIFY(button);
    QVERIFY(!button->isVisible());
    QSignalSpy returned(button, SIGNAL(returned(double)));
    show(button, 12'000);
    QTRY_VERIFY(button->isVisible());
    QQuickItem* icon = ui.find(QStringLiteral("returnIcon"));
    QVERIFY(icon);
    QVERIFY2(icon->property("source").toUrl().toString().endsWith(
                 QStringLiteral("icons/play_back.svg")),
             qPrintable(icon->property("source").toUrl().toString()));
    ui.shot(QStringLiteral("shown"));
    ui.tap(button);
    QTRY_COMPARE(returned.count(), 1);
    QCOMPARE(returned.at(0).at(0).toDouble(), 12'000.0);
    QVERIFY(!button->isVisible());
  }

  // Untouched, it goes away by itself, after ReturnOfferAnim's 6 s.
  void itHidesAfterAWhile() {
    UiHarness ui;
    QQuickItem* button = ui.load(QStringLiteral("MediaPlayer"),
                                 QStringLiteral("ReturnButton"), {});
    QVERIFY(button);
    QElapsedTimer clock;
    clock.start();
    show(button, 5'000);
    QTRY_VERIFY(button->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!button->isVisible(), 8'000);
    // It stayed its time: a wait of 0 would hide it at once.
    QVERIFY2(clock.elapsed() >= 5'500,
             qPrintable(QString::number(clock.elapsed())));
  }
};

QTEST_MAIN(TestUiReturnButton)
#include "tst_ui_returnbutton.moc"

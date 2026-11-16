// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QSignalSpy>
#include <QTest>
#include <QVariant>

#include "uiharness.h"

// The buttons in the video's middle (MediaControls' CenterTransport, the
// YouTube-style pause of 2026-11-16) as the finger uses them.
class TestUiCenterTransport : public QObject {
  Q_OBJECT

 private slots:
  // Each button says what it was tapped for; play shows what a tap does.
  void eachButtonAsksForItsOwn() {
    UiHarness ui;
    QQuickItem* middle = ui.load(QStringLiteral("MediaControls"),
                                 QStringLiteral("CenterTransport"),
                                 {{QStringLiteral("playing"), true}});
    QVERIFY(middle);
    QTRY_VERIFY(ui.find(QStringLiteral("centerPlay")));
    QCOMPARE(ui.find(QStringLiteral("centerPlay"))
                 ->property("source")
                 .toUrl()
                 .fileName(),
             QStringLiteral("Stop_Icon.svg"));
    QSignalSpy play(middle, SIGNAL(playTapped()));
    QSignalSpy previous(middle, SIGNAL(previousTapped()));
    QSignalSpy next(middle, SIGNAL(nextTapped()));
    ui.tap(ui.find(QStringLiteral("centerPlay")));
    QTRY_COMPARE(play.count(), 1);
    ui.tap(ui.find(QStringLiteral("centerPrevious")));
    QTRY_COMPARE(previous.count(), 1);
    ui.tap(ui.find(QStringLiteral("centerNext")));
    QTRY_COMPARE(next.count(), 1);
    QCOMPARE(play.count(), 1);  // Each tap only its own.
    // Paused: ▶ waits in the middle.
    middle->setProperty("playing", false);
    QTRY_COMPARE(ui.find(QStringLiteral("centerPlay"))
                     ->property("source")
                     .toUrl()
                     .fileName(),
                 QStringLiteral("Play_Icon.svg"));
    ui.shot(QStringLiteral("paused"));
  }

  // One entry alone (or a picture): no previous or next.
  void nothingToSkipShowsPlayAlone() {
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("MediaControls"),
                    QStringLiteral("CenterTransport"),
                    {{QStringLiteral("canSkip"), false}}));
    QTRY_VERIFY(ui.find(QStringLiteral("centerPlay")));
    QVERIFY(ui.find(QStringLiteral("centerPlay"))->isVisible());
    QVERIFY(!ui.find(QStringLiteral("centerPrevious"))->isVisible());
    QVERIFY(!ui.find(QStringLiteral("centerNext"))->isVisible());
  }
};

QTEST_MAIN(TestUiCenterTransport)
#include "tst_ui_centertransport.moc"

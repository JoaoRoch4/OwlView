// SPDX-License-Identifier: BSD-3-Clause

#include <QPoint>
#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariantMap>

#include "preferences.h"
#include "uiharness.h"

// VideoGestures' double tap on a picture in full screen (the user,
// 2026-12-16: "duplo clique em tela cheia amplia a imagem"): it zooms in
// where it fell, on a side too (a picture has nothing to seek); zoomed, it
// zooms back out; on a video, the middle still toggles full screen.
namespace {

constexpr int kHeight = 600;

}  // namespace

class TestUiVideoGestures : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void aDoubleTapOnAPictureZoomsInWhereItFell() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* gestures = load(ui, true, false);
    QVERIFY(gestures);
    QSignalSpy zoomIn(gestures, SIGNAL(zoomInRequested(double, double)));
    QSignalSpy seek(gestures, SIGNAL(seekRequested(int)));
    QSignalSpy fullScreen(gestures, SIGNAL(centreDoubleTapped()));
    // On the left third, where a video's double tap seeks back.
    const QPoint at(60, 300);
    doubleTap(ui, at);
    QTRY_COMPARE(zoomIn.count(), 1);
    QCOMPARE(zoomIn.at(0).at(0).toDouble(), 60.0);
    QCOMPARE(zoomIn.at(0).at(1).toDouble(), 300.0);
    QCOMPARE(seek.count(), 0);
    QCOMPARE(fullScreen.count(), 0);
  }

  void zoomedADoubleTapZoomsBackOut() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* gestures = load(ui, true, true);
    QVERIFY(gestures);
    QSignalSpy zoomIn(gestures, SIGNAL(zoomInRequested(double, double)));
    QSignalSpy reset(gestures, SIGNAL(zoomResetRequested()));
    doubleTap(ui, QPoint(180, 300));
    QTRY_COMPARE(reset.count(), 1);
    QCOMPARE(zoomIn.count(), 0);
  }

  void onAVideoTheMiddleStillTogglesFullScreen() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* gestures = load(ui, false, false);
    QVERIFY(gestures);
    QSignalSpy zoomIn(gestures, SIGNAL(zoomInRequested(double, double)));
    QSignalSpy fullScreen(gestures, SIGNAL(centreDoubleTapped()));
    doubleTap(ui, QPoint(180, 300));
    QTRY_COMPARE(fullScreen.count(), 1);
    QCOMPARE(zoomIn.count(), 0);
  }

 private:
  static QQuickItem* load(UiHarness& ui, bool zoomOnDoubleTap, bool zoomed) {
    QQuickItem* gestures =
        ui.load(QStringLiteral("Ui"), QStringLiteral("VideoGestures"),
                QVariantMap{{QStringLiteral("height"), kHeight},
                            {QStringLiteral("zoomOnDoubleTap"), zoomOnDoubleTap},
                            {QStringLiteral("zoomed"), zoomed}});
    if (gestures) gestures->setObjectName(QStringLiteral("gestures"));
    return gestures;
  }

  // Two quick taps at the same place, inside the double tap's window.
  static void doubleTap(UiHarness& ui, QPoint at) {
    QTest::mouseClick(&ui.view(), Qt::LeftButton, {}, at);
    QTest::mouseClick(&ui.view(), Qt::LeftButton, {}, at, 60);
    ui.shot(QStringLiteral("doubletap"));
  }
};

QTEST_MAIN(TestUiVideoGestures)
#include "tst_ui_videogestures.moc"

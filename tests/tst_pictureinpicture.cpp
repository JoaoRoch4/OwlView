// SPDX-License-Identifier: BSD-3-Clause

#include <QList>
#include <QRect>
#include <QSignalSpy>
#include <QSize>
#include <QStandardPaths>
#include <QTest>

#include "pictureinpicture.h"
#include "preferences.h"

using owl::android::screen::PictureInPicture;

namespace {

// What Android was told, in order.
QList<PictureInPicture::Request>& told() {
  static QList<PictureInPicture::Request> told;
  return told;
}
void tell(const PictureInPicture::Request& request) { told().append(request); }

}  // namespace

// The video in a small window over the other apps: what Android is told of it,
// and what it says back.
class TestPictureInPicture : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { told().clear(); }

  // Android refuses a shape past 2.39 to 1, and with it the whole request.
  void theShapeStaysWithinAndroids() {
    const auto ratio = [](double aspect) {
      const QSize shape = PictureInPicture::shapeOf(aspect);
      return static_cast<double>(shape.width()) / shape.height();
    };
    QVERIFY(qAbs(ratio(16.0 / 9) - 16.0 / 9) < 0.001);
    QVERIFY(qAbs(ratio(9.0 / 16) - 9.0 / 16) < 0.001);
    QVERIFY(ratio(4) < 2.39 && ratio(4) > 2.3);
    QVERIFY(ratio(0.1) > 1 / 2.39 && ratio(0.1) < 1 / 2.3);
    QCOMPARE(PictureInPicture::shapeOf(0), QSize(16, 9));
  }

  // Only a video that plays goes along when the user leaves, and at once: the
  // user may leave right after the play or the pause.
  void leavingTakesWhatPlays() {
    PictureInPicture pip(true, &tell);
    pip.setReady(true);
    QCOMPARE(told().size(), 1);
    QVERIFY(told().last().automatic);
    QVERIFY(!told().last().enter);
    pip.setReady(false);
    QCOMPARE(told().size(), 2);
    QVERIFY(!told().last().automatic);
  }

  // The settings' switch: the button still works.
  void switchedOffOnlyTheButtonEnters() {
    owl::core::Preferences prefs(nullptr);
    prefs.setAutoPictureInPicture(false);
    PictureInPicture pip(true, &tell);
    pip.setReady(true);
    for (const PictureInPicture::Request& request : told()) {
      QVERIFY(!request.automatic);
    }
    pip.enter();
    QVERIFY(told().last().enter);
    QVERIFY(!told().last().automatic);
    prefs.setAutoPictureInPicture(true);
    QTRY_VERIFY(told().last().automatic);
    QVERIFY(!told().last().enter);
  }

  // A layout moves the frame many times: told once, where it ended.
  void aMovingFrameIsToldOnce() {
    PictureInPicture pip(true, &tell);
    pip.setReady(true);
    told().clear();
    for (int y = 0; y <= 100; y += 10) pip.setFrame(QRectF(0, y, 320, 180));
    pip.setAspect(320.0 / 180);
    QVERIFY(told().isEmpty());
    QTRY_COMPARE(told().size(), 1);
    QTest::qWait(150);
    QCOMPARE(told().size(), 1);
    QCOMPARE(told().last().frame.size() * 180 / 320,
             QSize(told().last().frame.height(),
                   told().last().frame.height() * 180 / 320));
    QCOMPARE(told().last().shape, PictureInPicture::shapeOf(320.0 / 180));
  }

  // In the small window the frame is the window's own, not a place to shrink
  // from; back in the app it is told again.
  void insideItsOwnFrameIsntTold() {
    PictureInPicture pip(true, &tell);
    pip.setFrame(QRectF(0, 100, 320, 180));
    pip.setReady(true);
    const QSignalSpy active(&pip, &PictureInPicture::activeChanged);
    const QSignalSpy closed(&pip, &PictureInPicture::closed);
    pip.changed(true, false);
    QVERIFY(pip.active());
    QTest::qWait(100);
    told().clear();
    pip.setFrame(QRectF(0, 0, 120, 68));
    QTest::qWait(150);
    QVERIFY(told().isEmpty());
    pip.enter();  // Already there.
    QVERIFY(told().isEmpty());
    pip.changed(false, false);
    QVERIFY(!pip.active());
    QTRY_COMPARE(told().size(), 1);
    QCOMPARE(active.count(), 2);
    QCOMPARE(closed.count(), 0);
  }

  // Its X, and not a tap that grows it back: the video stops.
  void itsXIsSaid() {
    PictureInPicture pip(true, &tell);
    const QSignalSpy closed(&pip, &PictureInPicture::closed);
    pip.changed(true, false);
    pip.changed(false, true);
    QCOMPARE(closed.count(), 1);
    QVERIFY(!pip.active());
  }

  void withoutItNothingIsTold() {
    PictureInPicture pip(false, &tell);
    pip.setReady(true);
    pip.setFrame(QRectF(0, 0, 10, 10));
    pip.enter();
    QTest::qWait(150);
    QVERIFY(told().isEmpty());
  }
};

QTEST_MAIN(TestPictureInPicture)
#include "tst_pictureinpicture.moc"

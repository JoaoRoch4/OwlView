// SPDX-License-Identifier: BSD-3-Clause

#include <QList>
#include <QRectF>
#include <QSignalSpy>
#include <QSizeF>
#include <QTest>

#include "preferences.h"
#include "videoaspect.h"

// How the video fills its frame (the user's request of 2026-11-28: a class
// for the video's aspect, chosen from the paused video's menu): Automatic is
// the rule of Settings → Playback; the others fit, fill, stretch, or force a
// shape on the video; a picture is never stretched nor cropped.
class TestVideoAspect : public QObject {
  Q_OBJECT

  // The phone in landscape (1604x720 px, 802x360 dp) and a 2560x1080 video.
  static constexpr double kWide = 2560.0 / 1080.0;
  static QSizeF phone() { return {802, 360}; }

  static void showVideo(VideoAspect& aspect, double video_aspect,
                        bool full_screen) {
    aspect.setFrame(phone());
    aspect.setVideoAspect(video_aspect);
    aspect.setFullScreen(full_screen);
  }

 private slots:
  // Automatic is today's rule (framepacing::cropsToFill): in full screen a
  // video of nearly the screen's shape fills it, cropping a sliver; one of
  // another shape keeps its bars; out of full screen nothing is cropped.
  void automaticIsTheSettingsRule() {
    VideoAspect aspect;
    QCOMPARE(aspect.mode(), VideoAspect::Auto);
    showVideo(aspect, kWide, true);
    QVERIFY(aspect.crops());
    QVERIFY(!aspect.stretches());
    QCOMPARE(aspect.box(), QRectF(QPointF(0, 0), phone()));
    aspect.setVideoAspect(4.0 / 3.0);
    QVERIFY(!aspect.crops());
    aspect.setVideoAspect(kWide);
    aspect.setFullScreen(false);
    QVERIFY(!aspect.crops());
    // Settings → Playback's other choices.
    aspect.setFullScreen(true);
    aspect.setFullScreenFill(Preferences::WholeVideo);
    QVERIFY(!aspect.crops());
    aspect.setFullScreenFill(Preferences::AlwaysFill);
    aspect.setVideoAspect(4.0 / 3.0);
    QVERIFY(aspect.crops());
  }

  // Fit never crops, Fill always does, Stretch drops the video's shape; all
  // three over the whole frame.
  void fitFillAndStretch() {
    VideoAspect aspect;
    showVideo(aspect, kWide, true);
    aspect.setMode(VideoAspect::Fit);
    QVERIFY(!aspect.crops());
    QVERIFY(!aspect.stretches());
    aspect.setMode(VideoAspect::Fill);
    aspect.setVideoAspect(4.0 / 3.0);
    aspect.setFullScreen(false);
    QVERIFY(aspect.crops());
    QVERIFY(!aspect.stretches());
    aspect.setMode(VideoAspect::Stretch);
    QVERIFY(!aspect.crops());
    QVERIFY(aspect.stretches());
    QCOMPARE(aspect.box(), QRectF(QPointF(0, 0), phone()));
  }

  // A forced shape: the video stretched into the widest box of that shape
  // the frame holds, in its middle.
  void aForcedShapeIsABoxInTheMiddle() {
    VideoAspect aspect;
    showVideo(aspect, 16.0 / 9.0, true);
    aspect.setMode(VideoAspect::Ratio21x9);
    QVERIFY(aspect.stretches());
    QVERIFY(!aspect.crops());
    // 802 / (21/9) = 343.7: as wide as the frame, bands above and below.
    const QRectF wide = aspect.box();
    QCOMPARE(wide.width(), 802.0);
    QCOMPARE(wide.height(), 802.0 * 9 / 21);
    QCOMPARE(wide.center(), QPointF(401, 180));
    // 4:3 in the same frame: as tall as it, bands at the sides.
    aspect.setMode(VideoAspect::Ratio4x3);
    const QRectF square = aspect.box();
    QCOMPARE(square.height(), 360.0);
    QCOMPARE(square.width(), 480.0);
    QCOMPARE(square.center(), QPointF(401, 180));
    aspect.setMode(VideoAspect::Ratio16x9);
    QCOMPARE(aspect.box().width() / aspect.box().height(), 16.0 / 9.0);
  }

  // A picture on show keeps its own shape, whole, whatever was chosen.
  void aPictureIsNeverStretched() {
    VideoAspect aspect;
    showVideo(aspect, kWide, true);
    aspect.setPicture(true);
    for (const VideoAspect::Mode mode :
         {VideoAspect::Auto, VideoAspect::Fill, VideoAspect::Stretch,
          VideoAspect::Ratio21x9}) {
      aspect.setMode(mode);
      QVERIFY(!aspect.crops());
      QVERIFY(!aspect.stretches());
      QCOMPARE(aspect.box(), QRectF(QPointF(0, 0), phone()));
    }
  }

  // No frame or no video yet: the whole frame, nothing cropped.
  void nothingToShowCropsNothing() {
    VideoAspect aspect;
    aspect.setMode(VideoAspect::Fill);
    QVERIFY(!aspect.crops());
    aspect.setMode(VideoAspect::Ratio21x9);
    QCOMPARE(aspect.box(), QRectF());
  }

  // The menu's choices, in order, each with its name; the mode notifies,
  // and an unknown value is refused.
  void theChoicesAndTheMode() {
    VideoAspect aspect;
    const QList<AspectChoice> choices = aspect.choices();
    QCOMPARE(choices.size(), qsizetype{7});
    QCOMPARE(choices.constFirst().mode, VideoAspect::Auto);
    QCOMPARE(choices.at(4).mode, VideoAspect::Ratio21x9);
    QCOMPARE(choices.at(4).text, QStringLiteral("21:9"));
    for (const AspectChoice& choice : choices) QVERIFY(!choice.text.isEmpty());
    QSignalSpy mode(&aspect, &VideoAspect::modeChanged);
    QSignalSpy changed(&aspect, &VideoAspect::changed);
    aspect.setMode(VideoAspect::Ratio4x3);
    aspect.setMode(VideoAspect::Ratio4x3);
    QCOMPARE(mode.count(), 1);
    QVERIFY(changed.count() >= 1);
    aspect.setMode(static_cast<VideoAspect::Mode>(42));
    QCOMPARE(aspect.mode(), VideoAspect::Ratio4x3);
  }
};

QTEST_GUILESS_MAIN(TestVideoAspect)
#include "tst_videoaspect.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QFile>
#include <QImage>
#include <QObject>
#include <QSize>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <cmath>

#include "softframes.h"

using owl::media::thumbs::SoftFrames;

/**
 * Pictures of a video the hardware decoder doesn't take, made on the CPU: the
 * seek bar's bubble and the scenes of a held thumbnail, which an AV1 video
 * never had (the user, 2026-12-23: "corrige o preview não aparecendo em
 * av1"). data/video/av1.mp4 is 640 × 360 in 10 bits, red, green and blue, a
 * second each from a key frame of its own; av1-turned.mp4 the same, lying on
 * its side.
 */
class SoftFramesTest : public QObject {
  Q_OBJECT

 private slots:
  void anAv1VideoIsKnown();
  void eachSecondHasItsPicture_data();
  void eachSecondHasItsPicture();
  void aTurnedVideoStands();
  void aPictureIsWrittenToFit();
  void nothingIsWrittenWithoutAFrame();

 private:
  static QString video(const char* name) {
    return QStringLiteral(TESTS_DATA_DIR "/video/") + QLatin1String(name);
  }
  /** Close to it: the codec and the JPEG move a colour a little. */
  static bool looksLike(const QColor& shown, const QColor& wanted) {
    return std::max({std::abs(shown.red() - wanted.red()),
                     std::abs(shown.green() - wanted.green()),
                     std::abs(shown.blue() - wanted.blue())}) < 24;
  }
};

void SoftFramesTest::anAv1VideoIsKnown() {
  const SoftFrames frames(video("av1.mp4"));
  QVERIFY(frames.isOpen());
  QVERIFY(frames.isAv1());
  const SoftFrames none(video("missing.mp4"));
  QVERIFY(!none.isOpen());
  QVERIFY(!none.isAv1());
}

void SoftFramesTest::eachSecondHasItsPicture_data() {
  QTest::addColumn<qint64>("ms");
  QTest::addColumn<QColor>("color");
  QTest::newRow("the start") << qint64{0} << QColor(Qt::red);
  QTest::newRow("between key frames") << qint64{1500} << QColor(Qt::green);
  QTest::newRow("the last second") << qint64{2100} << QColor(Qt::blue);
  // A drag goes back too: the decoder starts over.
  QTest::newRow("back") << qint64{1000} << QColor(Qt::green);
}

void SoftFramesTest::eachSecondHasItsPicture() {
  QFETCH(const qint64, ms);
  QFETCH(const QColor, color);
  SoftFrames frames(video("av1.mp4"));
  // The end first, then the one wanted, from the same open file.
  QVERIFY(!frames.keyFrame(2500, QSize(320, 180)).isNull());
  const QImage image = frames.keyFrame(ms, QSize(320, 180));
  QCOMPARE(image.size(), QSize(320, 180));
  QVERIFY2(looksLike(image.pixelColor(160, 90), color),
           qPrintable(image.pixelColor(160, 90).name()));
}

void SoftFramesTest::aTurnedVideoStands() {
  SoftFrames frames(video("av1-turned.mp4"));
  // 360 × 640 as it shows: as high as the room, never wider.
  const QImage image = frames.keyFrame(0, QSize(512, 288));
  QCOMPARE(image.size(), QSize(162, 288));
}

void SoftFramesTest::aPictureIsWrittenToFit() {
  const QTemporaryDir folder;
  QVERIFY(folder.isValid());
  const QString file = folder.filePath(QStringLiteral("t1-512.jpg"));
  SoftFrames frames(video("av1.mp4"));
  QVERIFY(frames.writeKeyFrame(1000, file, QSize(512, 288)));
  const QImage written(file);
  QCOMPARE(written.size(), QSize(512, 288));
  QVERIFY(looksLike(written.pixelColor(256, 144), QColor(Qt::green)));
}

void SoftFramesTest::nothingIsWrittenWithoutAFrame() {
  const QTemporaryDir folder;
  QVERIFY(folder.isValid());
  const QString file = folder.filePath(QStringLiteral("none.jpg"));
  SoftFrames frames(video("missing.mp4"));
  QVERIFY(!frames.writeKeyFrame(0, file, QSize(512, 288)));
  QVERIFY(!QFile::exists(file));
}

QTEST_GUILESS_MAIN(SoftFramesTest)
#include "tst_softframes.moc"

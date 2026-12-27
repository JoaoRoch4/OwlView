// SPDX-License-Identifier: BSD-3-Clause
// The player's strip under a finger, in the app's own stage (VideoStage with
// VideoGestures over it, as UiMain puts them), over a real queue of pictures.
// Until 2026-12-26 this file had a copy of the stage's animation, wired another
// way: it passed while the app's ran each throw to the last one's goal.

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QPoint>
#include <QPointF>
#include <QPointingDevice>
#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "playlistmodel.h"
#include "preferences.h"
#include "stagestrip.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT class.

namespace {

const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    id: root\n"
    "    required property PlayQueue queue\n"
    "    property bool video: false\n"
    "    signal tapped()\n"
    "    signal scrubbed()\n"
    "    signal chosen(int row)\n"
    "    property int wakes: 0\n"
    "    width: 360\n"
    "    height: 802\n"
    "    Rectangle { anchors.fill: parent; color: \"black\" }\n"
    "    PointerWake {\n"
    "        anchors.fill: parent\n"
    "        touched: gestures.touched\n"
    "        onMoved: root.wakes++\n"
    "    }\n"
    "    PlayerSession { id: session; queue: root.queue }\n"
    "    VideoStage {\n"
    "        id: stage\n"
    "        objectName: \"stage\"\n"
    "        anchors.fill: parent\n"
    "        player: session\n"
    "        showingImage: !root.video\n"
    "        onRowChosen: (row) => root.chosen(row)\n"
    "        VideoGestures {\n"
    "            id: gestures\n"
    "            objectName: \"gestures\"\n"
    "            anchors.fill: parent\n"
    "            strip: stage.strip\n"
    "            onSingleTapped: root.tapped()\n"
    "            onScrubbed: root.scrubbed()\n"
    "        }\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};
  QTemporaryDir dir;
  owl::library::playlist::PlaylistModel queue;
  UiHarness ui;  // Last: its items go first.
  QQuickItem* root = nullptr;
  owl::media::playback::StageStrip* strip = nullptr;  // The stage's.

  // Five 3:4 pictures, each of a color: 480 px tall on a 360 px screen.
  bool open(int current = 2) {
    queue.clear();
    const QList<QColor> colors{Qt::red, Qt::green, Qt::blue, Qt::yellow,
                               Qt::cyan};
    QList<QUrl> files;
    for (const QColor& color : colors) {
      QImage image(QSize(300, 400), QImage::Format_RGB32);
      image.fill(color);
      const QString path =
          dir.filePath(QStringLiteral("%1.png").arg(files.size()));
      image.save(path);
      files.append(QUrl::fromLocalFile(path));
    }
    queue.append(files);
    queue.setCurrentIndex(current);
    root = ui.loadInline(
        kScene,
        {{QStringLiteral("queue"),
          QVariant::fromValue<owl::library::playlist::PlayQueue*>(&queue)}});
    const QQuickItem* stage = ui.find(QStringLiteral("stage"));
    if (root == nullptr || stage == nullptr) return false;
    strip = stage->property("strip").value<owl::media::playback::StageStrip*>();
    if (strip == nullptr) return false;
    // The player plays what is chosen.
    QObject::connect(strip, &owl::media::playback::StageStrip::chosen, &queue,
                     &owl::library::playlist::PlaylistModel::setCurrentIndex);
    return true;
  }
  QQuickItem* gestures() const { return ui.find(QStringLiteral("gestures")); }
  // Where the queue's row is on the screen, by its item in the strip.
  QPointF placeOf(int row) const {
    const QQuickItem* page = ui.find(QStringLiteral("stripPage%1").arg(row));
    return page ? page->mapToScene(QPointF()) : QPointF(-9999, -9999);
  }
  // A gentle throw: some 600 px/s. Each step waits, as a finger's moves do:
  // QTest only writes slide()'s 16 ms in the events, and the strip's clock
  // saw them all in one instant.
  void toss(int by) {
    ui.press(gestures());
    for (int step = 0; step < 6; ++step) {
      ui.slide(QPointF(0, by / 6.0), 1);
      ui.keep(16);
    }
  }
  bool stopped() const {
    return QTest::qWaitFor([this] { return !strip->settling(); }, 10000);
  }
  QColor at(int x, int y) { return ui.view().grabWindow().pixelColor(x, y); }
};

}  // namespace

class TestUiStageStrip : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // At rest already, the ends of the ones around show, glued; scrolled, the
  // strip stops between two.
  void upAndDownGlued() {
    Scene scene;
    QVERIFY(scene.open());
    // Blue from 161 to 641, green over it and yellow under.
    QTRY_COMPARE(scene.at(180, 400), QColor(Qt::blue));
    QTRY_COMPARE(scene.at(180, 155), QColor(Qt::green));
    QTRY_COMPARE(scene.at(180, 647), QColor(Qt::yellow));
    scene.ui.press(scene.gestures());
    scene.ui.slide(QPointF(0, -300));
    scene.ui.keep(200);  // Still: no fling.
    scene.ui.shot(QStringLiteral("between"));
    scene.ui.lift();
    QTRY_VERIFY(!scene.strip->settling());
    // Between blue and yellow: the one in the middle is on show now.
    QTRY_COMPARE(scene.at(180, 100), QColor(Qt::blue));
    QTRY_COMPARE(scene.at(180, 600), QColor(Qt::yellow));
    QCOMPARE(scene.queue.currentIndex(), 3);
  }

  // Let go, it stays there, the second time and the third as the first (the
  // user, 2026-12-26: "Olha como tá horrível o Infinite Scroll": it jumped to
  // where the throw before had ended, often past the last one, all black).
  void eachTimeItStaysWhereItIsLetGo() {
    Scene scene;
    QVERIFY(scene.open());
    for (const int by : {-300, 190, -260, -210}) {
      scene.ui.press(scene.gestures());
      scene.ui.slide(QPointF(0, by));
      scene.ui.keep(200);  // Still: no fling.
      const int row = scene.queue.currentIndex();
      const QPointF there = scene.placeOf(row);
      scene.ui.lift();
      QVERIFY(scene.stopped());
      QTest::qWait(100);  // And nothing moves it after.
      QCOMPARE(scene.placeOf(row), there);
    }
  }

  // Thrown, it goes on the way it was thrown, each time. From the middle and
  // not far: at an end it can only come back.
  void eachThrowGoesItsWay() {
    Scene scene;
    QVERIFY(scene.open());
    for (const int by : {-60, 70, -60, 70}) {
      scene.toss(by);
      const int row = scene.queue.currentIndex();
      const qreal there = scene.placeOf(row).y();
      scene.ui.lift();
      QVERIFY(scene.strip->settling());
      QVERIFY(scene.stopped());
      const qreal gone = scene.placeOf(row).y() - there;
      QVERIFY2(
          gone * by > 0,
          qPrintable(QStringLiteral("thrown %1, went %2").arg(by).arg(gone)));
      // Something is in the middle of the screen: never past an end.
      QVERIFY(scene.at(180, 401) != QColor(Qt::black));
    }
  }

  // Pulled past the last one and taken away by a second finger (the
  // brightness's): back to the last one all the same.
  void aSecondFingerPastTheEnd() {
    Scene scene;
    QVERIFY(scene.open(4));
    const QPointF rest = scene.placeOf(4);
    scene.ui.press(scene.gestures());
    scene.ui.slide(QPointF(0, -300));
    QVERIFY(scene.placeOf(4).y() < rest.y() - 40);
    QQuickItem* taken = scene.ui.view().mouseGrabberItem();
    QVERIFY(taken);
    taken->ungrabMouse();
    QVERIFY(scene.stopped());
    QCOMPARE(scene.placeOf(4), rest);
    scene.ui.lift();
  }

  // A finger that scrolls brings no controls: Qt makes its moves a mouse's
  // hover too. A mouse's do.
  void aFingerBringsNoControls() {
    Scene scene;
    QVERIFY(scene.open());
    QPointingDevice* touch = QTest::createTouchDevice();
    QTest::touchEvent(&scene.ui.view(), touch).press(0, QPoint(180, 500));
    for (int y = 490; y >= 300; y -= 10) {
      QTest::touchEvent(&scene.ui.view(), touch).move(0, QPoint(180, y));
      QTest::qWait(16);
    }
    QTest::touchEvent(&scene.ui.view(), touch).release(0, QPoint(180, 300));
    QVERIFY(scene.stopped());
    QVERIFY(scene.placeOf(2).y() < 100);  // It did scroll.
    QCOMPARE(scene.root->property("wakes").toInt(), 0);
    QTest::mouseMove(&scene.ui.view(), QPoint(100, 100));
    QTest::mouseMove(&scene.ui.view(), QPoint(140, 160), 20);
    QTRY_VERIFY(scene.root->property("wakes").toInt() > 0);
  }

  void aThrowRunsAndATapStopsIt() {
    Scene scene;
    QVERIFY(scene.open());
    const QSignalSpy tapped(scene.root, SIGNAL(tapped()));
    scene.ui.press(scene.gestures());
    scene.ui.slide(QPointF(0, 300), 6);
    scene.ui.lift();
    QTRY_VERIFY(scene.strip->settling());
    scene.ui.press(scene.gestures());
    QVERIFY(!scene.strip->settling());
    scene.ui.lift();
    QTest::qWait(500);  // Past the double tap's window: that was no tap.
    QCOMPARE(tapped.count(), 0);
    QVERIFY(scene.queue.currentIndex() < 2);
  }

  // A finger that goes sideways moves nothing until the button turned it.
  void sidewaysGlued() {
    Scene scene;
    QVERIFY(scene.open());
    const QPointF rest = scene.placeOf(2);
    scene.ui.press(scene.gestures());
    scene.ui.slide(QPointF(-194, 0));
    QCOMPARE(scene.placeOf(2), rest);
    scene.ui.lift();
    QCOMPARE(scene.queue.currentIndex(), 2);
    scene.prefs.setSwipeSideways(true);
    scene.ui.press(scene.gestures());
    scene.ui.slide(QPointF(-194, 0));
    scene.ui.keep(200);
    // Side by side: blue to 180, yellow from there.
    QTRY_COMPARE(scene.at(60, 400), QColor(Qt::blue));
    QTRY_COMPARE(scene.at(300, 400), QColor(Qt::yellow));
    scene.ui.shot(QStringLiteral("sideways"));
    scene.ui.lift();
    QTRY_VERIFY(!scene.strip->settling());

    // On a video it is the seek's.
    scene.root->setProperty("video", true);
    const QSignalSpy scrubbed(scene.root, SIGNAL(scrubbed()));
    scene.ui.press(scene.gestures());
    scene.ui.keep(300);  // Past the quick swipe's time.
    scene.ui.slide(QPointF(-120, 0));
    scene.ui.lift();
    QTRY_VERIFY(scrubbed.count() > 0);
  }
};

QTEST_MAIN(TestUiStageStrip)
#include "tst_ui_stagestrip.moc"

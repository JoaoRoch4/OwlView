// SPDX-License-Identifier: BSD-3-Clause
// The player's strip under a finger (StripPages and VideoGestures, as in
// VideoStage), over a real queue of pictures.

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QPoint>
#include <QPointF>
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
    "    required property StageStrip strip\n"
    "    signal tapped()\n"
    "    signal scrubbed()\n"
    "    width: 360\n"
    "    height: 802\n"
    "    Connections {\n"
    "        target: root.strip\n"
    "        function onSettlingChanged(): void {\n"
    "            if (root.strip.settling) running.restart()\n"
    "            else running.stop()\n"
    "        }\n"
    "    }\n"
    "    NumberAnimation {\n"
    "        id: running\n"
    "        target: root.strip\n"
    "        property: \"along\"\n"
    "        to: root.strip.goal\n"
    "        duration: root.strip.settleMs\n"
    "        easing.type: Easing.OutQuad\n"
    "        onFinished: root.strip.arrive()\n"
    "    }\n"
    "    StripPages { strip: root.strip }\n"
    "    VideoGestures {\n"
    "        objectName: \"gestures\"\n"
    "        anchors.fill: parent\n"
    "        strip: root.strip\n"
    "        onSingleTapped: root.tapped()\n"
    "        onScrubbed: root.scrubbed()\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};
  QTemporaryDir dir;
  owl::library::playlist::PlaylistModel queue;
  owl::media::playback::StageStrip strip;
  UiHarness ui;  // Last: its items go first.
  QQuickItem* root = nullptr;

  // Five 3:4 pictures, each of a color: 480 px tall on a 360 px screen.
  bool open() {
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
    queue.setCurrentIndex(2);
    strip.setWidth(360);
    strip.setHeight(802);
    strip.setQueue(&queue);
    strip.setEnabled(true);
    QObject::connect(&strip, &owl::media::playback::StageStrip::chosen, &queue,
                     &owl::library::playlist::PlaylistModel::setCurrentIndex);
    root = ui.loadInline(
        kScene, {{QStringLiteral("strip"), QVariant::fromValue(&strip)}});
    return root != nullptr;
  }
  QQuickItem* gestures() const { return ui.find(QStringLiteral("gestures")); }
  QColor at(int x, int y) const {
    return ui.view().grabWindow().pixelColor(x, y);
  }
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
    QTRY_VERIFY(!scene.strip.settling());
    // Between blue and yellow: the one in the middle is on show now.
    QTRY_COMPARE(scene.at(180, 100), QColor(Qt::blue));
    QTRY_COMPARE(scene.at(180, 600), QColor(Qt::yellow));
    QCOMPARE(scene.queue.currentIndex(), 3);
  }

  void aThrowRunsAndATapStopsIt() {
    Scene scene;
    QVERIFY(scene.open());
    const QSignalSpy tapped(scene.root, SIGNAL(tapped()));
    scene.ui.press(scene.gestures());
    scene.ui.slide(QPointF(0, 300), 6);
    scene.ui.lift();
    QTRY_VERIFY(scene.strip.settling());
    scene.ui.press(scene.gestures());
    QVERIFY(!scene.strip.settling());
    scene.ui.lift();
    QTest::qWait(500);  // Past the double tap's window: that was no tap.
    QCOMPARE(tapped.count(), 0);
    QVERIFY(scene.queue.currentIndex() < 2);
  }

  void sidewaysGlued() {
    Scene scene;
    QVERIFY(scene.open());
    scene.ui.press(scene.gestures());
    scene.ui.slide(QPointF(-194, 0));
    scene.ui.keep(200);
    // Side by side: blue to 180, yellow from there.
    QTRY_COMPARE(scene.at(60, 400), QColor(Qt::blue));
    QTRY_COMPARE(scene.at(300, 400), QColor(Qt::yellow));
    scene.ui.shot(QStringLiteral("sideways"));
    scene.ui.lift();
    QTRY_VERIFY(!scene.strip.settling());

    // On a video it is the seek's.
    scene.strip.setSeeks(true);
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

// SPDX-License-Identifier: BSD-3-Clause
// The player's pages as a finger turns them (StagePages under VideoGestures,
// as in VideoStage and UiMain), over a real queue of pictures.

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

#include "neighbours.h"
#include "playlistmodel.h"
#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT class.

namespace {

const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    id: root\n"
    "    required property Neighbours around\n"
    "    property url shown\n"
    "    property bool picture: true\n"
    "    property int next: 0\n"
    "    property int previous: 0\n"
    "    signal up()\n"
    "    signal scrubbed()\n"
    "    width: 360\n"
    "    height: 802\n"
    "    StagePicture {\n"
    "        objectName: \"stage\"\n"
    "        width: 360\n"
    "        height: 802\n"
    "        x: pages.pager.x\n"
    "        y: pages.pager.y\n"
    "        source: root.shown\n"
    "    }\n"
    "    StagePages {\n"
    "        id: pages\n"
    "        anchors.fill: parent\n"
    "        neighbours: root.around\n"
    "        picture: root.picture\n"
    "        onTurned: step => {\n"
    "            if (step > 0) root.next += 1\n"
    "            else root.previous += 1\n"
    "        }\n"
    "    }\n"
    "    VideoGestures {\n"
    "        objectName: \"gestures\"\n"
    "        anchors.fill: parent\n"
    "        pager: pages.pager\n"
    "        onSwipedUp: root.up()\n"
    "        onScrubbed: root.scrubbed()\n"
    "    }\n"
    "}\n";

QUrl makePicture(const QTemporaryDir& dir, const QString& name, QColor color) {
  QImage image(QSize(360, 802), QImage::Format_RGB32);
  image.fill(color);
  const QString path = dir.filePath(name);
  image.save(path);
  return QUrl::fromLocalFile(path);
}

struct Scene {
  owl::core::Preferences prefs{nullptr};
  QTemporaryDir dir;
  owl::library::playlist::PlaylistModel queue;
  owl::media::playback::Neighbours around;
  UiHarness ui;  // Last: its items go first.
  QQuickItem* root = nullptr;

  bool open() {
    queue.clear();
    queue.append({makePicture(dir, QStringLiteral("a.png"), Qt::red),
                  makePicture(dir, QStringLiteral("b.png"), Qt::green),
                  makePicture(dir, QStringLiteral("c.png"), Qt::blue)});
    queue.setCurrentIndex(1);
    around.setQueue(&queue);
    root = ui.loadInline(
        kScene, {{QStringLiteral("around"), QVariant::fromValue(&around)},
                 {QStringLiteral("shown"), queue.source(1)}});
    return root != nullptr;
  }
  QQuickItem* gestures() const { return ui.find(QStringLiteral("gestures")); }
  int count(const char* name) const { return root->property(name).toInt(); }
};

}  // namespace

class TestUiStagePages : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Up: the page goes with the finger, the next one under it, then turns.
  void upBringsTheNext() {
    Scene scene;
    QVERIFY(scene.open());
    scene.ui.press(scene.gestures());
    scene.ui.slide(QPointF(0, -300));
    const QQuickItem* coming = scene.ui.find(QStringLiteral("comingPage"));
    QVERIFY(coming);
    QTRY_VERIFY(coming->isVisible());
    const QQuickItem* stage = scene.ui.find(QStringLiteral("stage"));
    QVERIFY(stage->y() < -200);
    QCOMPARE(coming->y(), stage->y() + 802);
    // Green above, the next one's blue below.
    QTRY_COMPARE(scene.ui.view().grabWindow().pixelColor(180, 780),
                 QColor(Qt::blue));
    scene.ui.shot(QStringLiteral("halfway"));
    scene.ui.lift();
    QTRY_COMPARE(scene.count("next"), 1);
    QTRY_VERIFY(!coming->isVisible());
    QCOMPARE(stage->y(), 0.0);
    QCOMPARE(scene.count("previous"), 0);
  }

  void downAndSidewaysToo() {
    Scene scene;
    QVERIFY(scene.open());
    scene.ui.drag(scene.gestures(), QPointF(0, 300));
    QTRY_COMPARE(scene.count("previous"), 1);
    scene.ui.drag(scene.gestures(), QPointF(-150, 0));
    QTRY_COMPARE(scene.count("next"), 1);
  }

  // A video sideways is the seek's; off, up is what it was.
  void aVideoSeeksAndOffItIsTheOldSwipe() {
    Scene scene;
    QVERIFY(scene.open());
    scene.root->setProperty("picture", false);
    const QSignalSpy scrubbed(scene.root, SIGNAL(scrubbed()));
    scene.ui.press(scene.gestures());
    scene.ui.keep(300);  // Past the quick swipe's time.
    scene.ui.slide(QPointF(-150, 0));
    scene.ui.lift();
    QTRY_VERIFY(scrubbed.count() > 0);
    QCOMPARE(scene.count("next"), 0);

    scene.prefs.setSwipePages(false);
    const QSignalSpy up(scene.root, SIGNAL(up()));
    scene.ui.drag(scene.gestures(), QPointF(0, -200));
    QTRY_COMPARE(up.count(), 1);
    QCOMPARE(scene.count("next"), 0);
  }
};

QTEST_MAIN(TestUiStagePages)
#include "tst_ui_stagepages.moc"

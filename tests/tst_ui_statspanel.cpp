// SPDX-License-Identifier: BSD-3-Clause

#include <owl/async/registry.h>

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QLocale>
#include <QMetaObject>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QQuickItem>
#include <QRectF>
#include <QSettings>
#include <QSize>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <algorithm>
#include <optional>

#include "fileactions_stub.h"
#include "inforows.h"
#include "preferences.h"
#include "uiharness.h"
#include "videostats.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

using owl::media::stats::Usage;
using owl::media::stats::VideoStats;
using owl::presentation::ui::InfoRow;

namespace {

// The video, the panel over it and the paused video's menu, as UiMain has
// them. A tap that reaches the video is counted.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtMultimedia\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    id: scene\n"
    "    property url video\n"
    "    property FileActions actions\n"
    "    property alias on: panel.on\n"
    "    property bool wide: false\n"
    "    property bool ground: false\n"
    "    property int touches: 0\n"
    "    readonly property bool playing:\n"
    "        player.playbackState === MediaPlayer.PlayingState\n"
    "    function menu() {\n"
    "        itemActions.openFor(scene.video, \"long.mp4\", 0, scene, 60, "
    "300)\n"
    "    }\n"
    "    function pause() { player.pause() }\n"
    "    MediaPlayer {\n"
    "        id: player\n"
    "        source: scene.video\n"
    "        loops: MediaPlayer.Infinite\n"
    "        videoOutput: output\n"
    "        Component.onCompleted: play()\n"
    "    }\n"
    "    VideoOutput { id: output; anchors.fill: parent }\n"
    "    Rectangle {\n"
    "        anchors.fill: parent\n"
    "        visible: scene.ground\n"
    "        color: \"#00ff00\"\n"
    "    }\n"
    "    TapHandler { onTapped: scene.touches++ }\n"
    "    StatsPanel {\n"
    "        id: panel\n"
    "        objectName: \"statsPanel\"\n"
    "        x: 8\n"
    "        y: 8\n"
    "        width: Math.min(implicitWidth, scene.width - 16)\n"
    "        player: player\n"
    "        decoder: \"Software (FFmpeg)\"\n"
    "        wide: scene.wide\n"
    "        offered: player.hasVideo\n"
    "    }\n"
    "    ItemActions {\n"
    "        id: itemActions\n"
    "        fileActions: scene.actions\n"
    "        draw: DrawVideoMenu {}\n"
    "        statsOffered: true\n"
    "        statsOn: panel.on\n"
    "        onStatsTapped: panel.on = !panel.on\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};
  owl::storage::FileActions actions;
  UiHarness ui;
  QQuickItem* root = nullptr;

  explicit Scene(QSize size = QSize(360, 802)) : ui(size) {}

  /** The video plays, the panel off. */
  bool open(bool wide = false) {
    root = ui.loadInline(
        kScene,
        {{QStringLiteral("video"), QUrl::fromLocalFile(QStringLiteral(
                                       TESTS_DATA_DIR "/media/long.mp4"))},
         {QStringLiteral("actions"), QVariant::fromValue(&actions)},
         {QStringLiteral("wide"), wide}});
    return root != nullptr && QTest::qWaitForWindowExposed(&ui.view()) &&
           QTest::qWaitFor(
               [this] { return root->property("playing").toBool(); });
  }

  QQuickItem* panel() const { return ui.find(QStringLiteral("statsPanel")); }
  bool shown() const { return panel()->isVisible(); }

  /** Holds the paused video and taps the menu's "Statistics". */
  bool tapInMenu() {
    QMetaObject::invokeMethod(root, "menu");
    const QObject* menu = root->findChild<QObject*>(QStringLiteral("itemMenu"));
    if (!QTest::qWaitFor([&] {
          return menu != nullptr && menu->property("opened").toBool();
        })) {
      return false;
    }
    ui.tap(ui.find(QStringLiteral("statsRow")));
    return QTest::qWaitFor([&] { return !menu->property("visible").toBool(); });
  }

  /** What the line named label says, in the video's lines or the phone's. */
  QString line(const QString& column, const QString& label) const {
    const QQuickItem* lines = ui.find(column);
    if (lines == nullptr) return {};
    for (const QQuickItem* row : lines->childItems()) {
      QString name;
      QString value;
      for (const QQuickItem* text : row->childItems()) {
        const QString what = text->property("text").toString();
        (text->objectName() == QLatin1String("statsLabel") ? name : value) =
            what;
      }
      if (name == label) return value;
    }
    return {};
  }
  QString video(const char* label) const {
    return line(QStringLiteral("statsVideo"), QString::fromLatin1(label));
  }
  QString phone(const char* label) const {
    return line(QStringLiteral("statsPhone"), QString::fromLatin1(label));
  }
};

/** Whether the statistics' own thread is alive. */
bool threadRuns() {
  return std::ranges::any_of(owl::async::threads(), [](const auto& thread) {
    return thread.name.starts_with("statistics");
  });
}

QString value(const QList<InfoRow>& rows, const char* label) {
  const auto row =
      std::ranges::find(rows, QString::fromLatin1(label), &InfoRow::label);
  return row != rows.end() ? row->value : QString();
}

}  // namespace

// The live statistics over the video (the user, 2026-12-24: "igual as
// estatísticas para nerd do YouTube, só que também com informações do
// celular"), over a real video that plays.
class TestUiStatsPanel : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QLocale::setDefault(QLocale::c());
  }
  void init() { QSettings().clear(); }

  // Off, it measures nothing and has no thread.
  void theMenuOpensItAndTheXClosesIt() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(!scene.shown());
    QVERIFY(!threadRuns());

    QVERIFY(scene.tapInMenu());
    QTRY_VERIFY(scene.shown());
    QTRY_VERIFY(!scene.phone("Memory").isEmpty());
    QVERIFY(threadRuns());

    scene.ui.tap(scene.ui.find(QStringLiteral("statsClose")));
    QTRY_VERIFY(!scene.shown());
    QTRY_VERIFY(!threadRuns());

    // And the menu's row again, on and off.
    QVERIFY(scene.tapInMenu());
    QTRY_VERIFY(scene.shown());
    QVERIFY(scene.tapInMenu());
    QTRY_VERIFY(!scene.shown());
  }

  void itTellsTheVideoAndThePhone() {
    Scene scene;
    QVERIFY(scene.open());
    scene.root->setProperty("on", true);
    QTRY_COMPARE(scene.video("Video"),
                 QStringLiteral("160 × 90 · 25 fps · H264"));
    QCOMPARE(scene.video("Decoder"), QStringLiteral("Software (FFmpeg)"));
    // Frames counted while it plays: some drawn each second, few lost.
    QTRY_VERIFY2(scene.video("Frames").contains(QStringLiteral(" fps · ")),
                 qPrintable(scene.video("Frames")));
    QTRY_VERIFY(!scene.video("Frames").endsWith(QStringLiteral("of 0")));
    QTRY_VERIFY(scene.phone("App").contains(QStringLiteral("% of the CPU")));
    QVERIFY(scene.phone("Memory").contains(QStringLiteral(" free of ")));
    // Android's to say.
    QVERIFY(scene.phone("Battery").isEmpty());
    // Paused, it says so.
    QMetaObject::invokeMethod(scene.root, "pause");
    QTRY_VERIFY(scene.video("Frames").startsWith(QStringLiteral("Paused")));
  }

  // No modal: a touch on it reaches the video under it, the X's aside.
  void touchesGoToTheVideo() {
    Scene scene;
    QVERIFY(scene.open());
    scene.root->setProperty("on", true);
    QTRY_VERIFY(!scene.phone("Memory").isEmpty());
    scene.ui.tap(scene.ui.find(QStringLiteral("statsVideo")));
    QTRY_COMPARE(scene.root->property("touches").toInt(), 1);
    QVERIFY(scene.shown());
    scene.ui.tap(scene.ui.find(QStringLiteral("statsClose")));
    QTRY_VERIFY(!scene.shown());
    QCOMPARE(scene.root->property("touches").toInt(), 1);
  }

  void itFitsBothWays_data() {
    QTest::addColumn<QSize>("window");
    QTest::newRow("portrait") << QSize(360, 802);
    QTest::newRow("landscape") << QSize(802, 360);
  }
  void itFitsBothWays() {
    QFETCH(QSize, window);
    const bool wide = window.width() > window.height();
    Scene scene(window);
    QVERIFY(scene.open(wide));
    scene.root->setProperty("on", true);
    QTRY_VERIFY(!scene.phone("Memory").isEmpty());
    const auto box = [&](const char* name) {
      const QQuickItem* item = scene.ui.find(QString::fromLatin1(name));
      return item->mapRectToScene(QRectF(QPointF(), item->size()));
    };
    const QRectF panel = box("statsPanel");
    QVERIFY(QRectF(QPointF(), window).contains(panel));
    QVERIFY(panel.contains(box("statsVideo")));
    QVERIFY(panel.contains(box("statsPhone")));
    QVERIFY(!box("statsVideo").intersects(box("statsPhone")));
    QCOMPARE(box("statsPhone").top() > box("statsVideo").bottom(), !wide);
    scene.ui.shot(QStringLiteral("stats"));
  }

  // GLES draws the ground and the graph; without it, a plain ground.
  void theGraphIsDrawn() {
    Scene scene;
    QVERIFY(scene.open());
    scene.root->setProperty("ground", true);
    scene.root->setProperty("on", true);
    const QQuickItem* graph = scene.ui.find(QStringLiteral("statsGraph"));
    const QQuickItem* plain = scene.ui.find(QStringLiteral("statsPlainGround"));
    if (!scene.ui.drawsShaders()) {
      QVERIFY(!graph->property("drawn").toBool());
      QVERIFY(plain->isVisible());
      QSKIP("No GLES offscreen (software scene graph): QT_QPA_PLATFORM=xcb");
    }
    QTRY_VERIFY(graph->property("drawn").toBool());
    QVERIFY(!plain->isVisible());
    // A second of the video: 25 bars at the right, against the ground.
    QTRY_VERIFY(!scene.video("Frames").endsWith(QStringLiteral("of 0")));
    const QRectF room = graph->property("graphArea").toRectF();
    QVERIFY(room.width() > 300 && room.height() > 40);
    const auto at = [&](qreal x, qreal y) {
      const QImage window = scene.ui.view().grabWindow();
      return window.pixelColor(
          (graph->mapToScene(QPointF(x, y)) * window.devicePixelRatio())
              .toPoint());
    };
    const auto light = [&](qreal x, qreal y) { return at(x, y).lightness(); };
    const qreal bottom = room.bottom() - 2;
    // Some column near the right end holds a bar; far left, none yet.
    const int empty = light(room.left() + 2, bottom);
    QTRY_VERIFY2(light(room.right() - 4, bottom) > empty + 40 ||
                     light(room.right() - 5, bottom) > empty + 40,
                 qPrintable(QStringLiteral("%1 against %2")
                                .arg(light(room.right() - 4, bottom))
                                .arg(empty)));
    // The ground is dark over the video's green, its corner cut round.
    QVERIFY(empty < 60);
    QCOMPARE(at(0, 0), QColor(QStringLiteral("#00ff00")));
    scene.ui.shot(QStringLiteral("graph"));
  }

  // The app hangs for a moment while the video plays: the frames that came
  // meanwhile are lost, and the graph has a bar in the late colour.
  void aStallLosesFrames() {
    Scene scene;
    QVERIFY(scene.open());
    scene.root->setProperty("ground", true);
    scene.root->setProperty("on", true);
    QTRY_VERIFY(scene.video("Frames").contains(QStringLiteral(" 0 lost of ")) &&
                !scene.video("Frames").endsWith(QStringLiteral("of 0")));
    // Ten frames' time with this thread, the window's, busy.
    QTest::qSleep(400);
    QTRY_VERIFY2(!scene.video("Frames").contains(QStringLiteral(" 0 lost of ")),
                 qPrintable(scene.video("Frames")));
    if (!scene.ui.drawsShaders()) return;
    const QQuickItem* graph = scene.ui.find(QStringLiteral("statsGraph"));
    const auto late = [&] {
      const QImage window = scene.ui.view().grabWindow();
      const qreal ratio = window.devicePixelRatio();
      const QRectF room =
          graph->mapRectToScene(graph->property("graphArea").toRectF());
      const int y = qRound((room.bottom() - 2) * ratio);
      for (int x = qRound(room.left() * ratio); x < room.right() * ratio; ++x) {
        const QColor color = window.pixelColor(x, y);
        if (color.red() > color.green() + 60) return true;
      }
      return false;
    };
    QTRY_VERIFY(late());
    scene.ui.shot(QStringLiteral("stall"));
  }

  void theVideosWords() {
    VideoStats::Video video{.size = {1920, 1080},
                            .fps = 23.976,
                            .codec = QStringLiteral("H.265"),
                            .playing = true,
                            .frames = {.decoded = 500, .lost = 3, .fps = 23.96},
                            .refresh_hz = 60};
    QList<InfoRow> rows = VideoStats::videoRows(video);
    QCOMPARE(value(rows, "Video"),
             QStringLiteral("1920 × 1080 · 23.98 fps · H.265"));
    QCOMPARE(value(rows, "Frames"), QStringLiteral("24 fps · 3 lost of 500"));
    // Two refreshes for one and three for the next: no whole number of them.
    QCOMPARE(value(rows, "Screen"), QStringLiteral("60 Hz"));
    QVERIFY(value(rows, "Decoder").isEmpty());
    // Held at 2x, each frame has half the refreshes.
    video.fps = 30;
    QVERIFY(value(VideoStats::videoRows(video), "Screen")
                .startsWith(QStringLiteral("60 Hz · 2 ")));
    video.rate = 2;
    QVERIFY(value(VideoStats::videoRows(video), "Screen")
                .startsWith(QStringLiteral("60 Hz · 1 ")));
    // Nothing known yet: no line of zeros.
    rows = VideoStats::videoRows({});
    QCOMPARE(rows.size(), 1);
    QCOMPARE(value(rows, "Frames"), QStringLiteral("Paused · 0 lost of 0"));
  }

  void thePhonesWords() {
    constexpr qint64 kMb = 1024 * 1024;
    const VideoStats::Phone phone{
        .processor = QStringLiteral("4 × Kryo Silver + 4 × Kryo Gold"),
        .cpu = 0.184,
        .usage = {.resident = 512 * kMb,
                  .free = 2048 * kMb,
                  .total = 6144 * kMb,
                  .khz = {1'612'000, 1'612'000, 2'112'000, 2'112'000},
                  .battery =
                      owl::android::app::Battery{
                          .percent = 73, .celsius = 38.4, .held_back = true}},
        .gpu = QStringLiteral("Adreno (TM) 610"),
        .gpu_ms = 4.21};
    const QList<InfoRow> rows = VideoStats::phoneRows(phone);
    QVERIFY(
        value(rows, "Processor")
            .startsWith(QStringLiteral("4 × Kryo Silver + 4 × Kryo Gold · ")));
    QVERIFY(value(rows, "Processor").contains(QStringLiteral("GHz")));
    QCOMPARE(value(rows, "App"), QStringLiteral("18 % of the CPU · 512.0 MB"));
    QCOMPARE(value(rows, "GPU"),
             QStringLiteral("Adreno (TM) 610 · 4.2 ms per frame"));
    QCOMPARE(value(rows, "Memory"), QStringLiteral("2.0 GB free of 6.0 GB"));
    QCOMPARE(value(rows, "Battery"),
             QStringLiteral("73 % · 38.4 °C · slowed down by heat"));
    // Before the first answer, no line at all.
    QVERIFY(VideoStats::phoneRows({}).isEmpty());
  }
};

QTEST_MAIN(TestUiStatsPanel)
#include "tst_ui_statspanel.moc"

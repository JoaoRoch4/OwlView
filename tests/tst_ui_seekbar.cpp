// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QDataStream>
#include <QFile>
#include <QImage>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickView>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "colors.h"
#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The seek bar over a sound that plays, as PlayerControls lays it. The whole
// can go out of sight, as the controls do under Home.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtMultimedia\n"
    "import MediaControls\n"
    "Item {\n"
    "    id: scene\n"
    "    width: 360\n"
    "    height: 802\n"
    "    property alias source: player.source\n"
    "    property alias position: player.position\n"
    "    property bool covered: false\n"
    "    property bool compact: true\n"
    "    MediaPlayer {\n"
    "        id: player\n"
    "        onMediaStatusChanged: {\n"
    "            if (mediaStatus === MediaPlayer.LoadedMedia)\n"
    "                play()\n"
    "        }\n"
    "    }\n"
    "    Item {\n"
    "        anchors.fill: parent\n"
    "        visible: !scene.covered\n"
    "        PlaybackSeekControl {\n"
    "            objectName: \"seekBar\"\n"
    "            width: parent.width\n"
    "            compact: scene.compact\n"
    "            mediaPlayer: player\n"
    "        }\n"
    "    }\n"
    "}\n";

// The bar's button while a video from the web is held for more to come: the
// player is paused, and still it is playing to who looks.
const QByteArray kWaiting =
    "import QtQuick\n"
    "import QtMultimedia\n"
    "import MediaControls\n"
    "Item {\n"
    "    id: scene\n"
    "    width: 360\n"
    "    height: 802\n"
    "    property int stops: 0\n"
    "    property alias playing: bar.playing\n"
    "    MediaPlayer { id: player }\n"
    "    PlaybackControl {\n"
    "        id: bar\n"
    "        width: parent.width\n"
    "        compact: true\n"
    "        mediaPlayer: player\n"
    "        waiting: scene.stops === 0\n"
    "        onWaitStopped: scene.stops++\n"
    "    }\n"
    "}\n";

// Ten minutes of silence (8 kHz, 8 bit): a song's bar, whose slider moves a
// pixel in some seconds.
constexpr quint32 kSeconds = 600;
constexpr quint32 kRate = 8000;

bool writeSilence(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly)) return false;
  const quint32 bytes = kSeconds * kRate;
  QDataStream out(&file);
  out.setByteOrder(QDataStream::LittleEndian);
  out.writeRawData("RIFF", 4);
  out << quint32{36 + bytes};
  out.writeRawData("WAVEfmt ", 8);
  out << quint32{16} << quint16{1} << quint16{1} << kRate << kRate << quint16{1}
      << quint16{8};
  out.writeRawData("data", 4);
  out << bytes;
  return file.write(QByteArray(bytes, char(-128))) == qint64{bytes};
}

struct Scene {
  owl::core::Preferences prefs{nullptr};
  UiHarness ui;
  QTemporaryDir folder;
  QQuickItem* root = nullptr;
  int frames = 0;

  // The sound playing, its first second gone.
  bool open() {
    const QString path = folder.filePath(QStringLiteral("silence.wav"));
    if (!writeSilence(path)) return false;
    root = ui.loadInline(
        kScene, {{QStringLiteral("source"), QUrl::fromLocalFile(path)}});
    if (!root) return false;
    QObject::connect(&ui.view(), &QQuickWindow::afterRendering, &ui.view(),
                     [this] { ++frames; });
    return QTest::qWaitFor([this] { return position() > 1000; }, 10000);
  }
  qlonglong position() const { return root->property("position").toLongLong(); }
  double shown() const {
    return ui.find(QStringLiteral("seekBar"))
        ->property("shownPosition")
        .toDouble();
  }
  // The frames drawn in ms, while the sound goes on.
  int framesIn(int ms) {
    const int before = frames;
    QTest::qWait(ms);
    return frames - before;
  }
};

// The two colours close enough: the gradient's steps and the rounding.
bool near(QColor a, QColor b) {
  constexpr int kStep = 12;
  return qAbs(a.red() - b.red()) <= kStep &&
         qAbs(a.green() - b.green()) <= kStep &&
         qAbs(a.blue() - b.blue()) <= kStep;
}

}  // namespace

// The seek bar of a sound that plays: what it costs (the user, 2026-12-22:
// "investiga o redesenho do vídeo atrás da Home e faz otimizações"). Each
// change of the player's position had the window drawn again, dozens a
// second, under Home too.
class TestUiSeekBar : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void unseenItDrawsNothing() {
    Scene scene;
    QVERIFY(scene.open());
    scene.root->setProperty("covered", true);
    QTest::qWait(300);
    const qlonglong from = scene.position();
    const double held = scene.shown();
    QCOMPARE(scene.framesIn(1500), 0);
    QVERIFY(scene.position() > from);
    QCOMPARE(scene.shown(), held);
  }

  // Back in sight, it is where the sound is, not where it was left.
  void seenAgainItCatchesUp() {
    Scene scene;
    QVERIFY(scene.open());
    scene.root->setProperty("covered", true);
    const double held = scene.shown();
    QTest::qWait(1500);
    scene.root->setProperty("covered", false);
    QVERIFY(scene.shown() >= held + 1000);
    QTRY_VERIFY(scene.shown() > held + 2000);
  }

  // The frame over the finger that drags blurs with `blur on` (the user,
  // 2026-12-26: "só borra o vídeo e a preview também"); its time doesn't.
  void thePreviewBlurs() {
    owl::core::Preferences prefs(nullptr);
    prefs.setBlurThumbs(false);
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* bar = scene.ui.find(QStringLiteral("seekBar"));
    QQuickItem* blur = UiHarness::inside(bar, QStringLiteral("thumbBlur"));
    QQuickItem* frame = UiHarness::inside(bar, QStringLiteral("seekFrame"));
    QVERIFY(blur && frame);
    QVERIFY(blur->isAncestorOf(frame));
    const auto blurred = [blur] {
      return QQmlProperty::read(blur, QStringLiteral("layer.enabled")).toBool();
    };
    QVERIFY(!blurred());
    prefs.setBlurThumbs(true);
    QVERIFY(blurred());
    prefs.setBlurThumbs(false);
    QVERIFY(!blurred());
  }

  // How far a video from the web came, a paler part of the bar; none for a
  // file (the user, 2026-12-24).
  void whatCameIsPaler() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* reach = nullptr;
    const QList<QQuickItem*> all =
        scene.root->findChildren<QQuickItem*>(QStringLiteral("reach"));
    for (QQuickItem* item : all) {
      if (item->parentItem()->isVisible()) reach = item;
    }
    QVERIFY(reach);
    QVERIFY(!reach->isVisible());
    scene.ui.find(QStringLiteral("seekBar"))->setProperty("reach", 0.5);
    QTRY_VERIFY(reach->isVisible());
    QVERIFY(qAbs(reach->width() - reach->parentItem()->width() / 2) < 1);
    scene.ui.shot(QStringLiteral("reach"));
  }

  // Held for more to come, the button pauses: it won't play on by itself.
  void theButtonStopsAWait() {
    const owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* root = ui.loadInline(kWaiting, {});
    QVERIFY(root);
    QVERIFY(root->property("playing").toBool());
    // The middle of the row: play and pause.
    QTest::mouseClick(&ui.view(), Qt::LeftButton, {}, QPoint(180, 38));
    QTRY_COMPARE(root->property("stops").toInt(), 1);
    QVERIFY(!root->property("playing").toBool());
  }

  // In sight, a frame when the clock or the slider's pixel changes: three
  // seconds of a song are some four, not a hundred.
  void aSongRedrawsOnlyWhatChanges() {
    Scene scene;
    QVERIFY(scene.open());
    QTest::qWait(500);
    const int drawn = scene.framesIn(3000);
    QVERIFY2(drawn >= 2 && drawn <= 12, qPrintable(QString::number(drawn)));
  }

  // What has played goes from the icons' blue to their purple, with the
  // phone upright and on its side (the user, 2026-12-23: "Azul e roxo e faz
  // deitado tambem"); each theme with its own.
  void whatPlayedIsBlueToPurple_data() {
    using owl::core::Preferences;
    QTest::addColumn<bool>("compact");
    QTest::addColumn<Preferences::Theme>("theme");
    QTest::newRow("upright") << true << Preferences::Dark;
    QTest::newRow("on its side") << false << Preferences::Dark;
    QTest::newRow("Vice City") << true << Preferences::ViceCity;
    QTest::newRow("Monochrome") << false << Preferences::Monochrome;
  }
  void whatPlayedIsBlueToPurple() {
    QFETCH(const bool, compact);
    QFETCH(const owl::core::Preferences::Theme, theme);
    using owl::presentation::style::Colors;
    Scene scene;
    QVERIFY(scene.open());
    scene.root->setProperty("compact", compact);
    scene.prefs.setTheme(theme);
    scene.root->setProperty("position", 300000);
    QTRY_VERIFY(scene.shown() >= 300000);
    QQuickItem* filled = nullptr;
    const QList<QQuickItem*> all =
        scene.root->findChildren<QQuickItem*>(QStringLiteral("filled"));
    for (QQuickItem* item : all) {
      if (item->isVisible()) filled = item;
    }
    QVERIFY(filled);
    QTRY_VERIFY(filled->width() > 60);
    const QImage image = scene.ui.view().grabWindow();
    const auto at = [&](double part) {
      const QPointF spot =
          filled->mapToScene({filled->width() * part, filled->height() / 2});
      return image.pixelColor((spot * image.devicePixelRatio()).toPoint());
    };
    // Three colours, the middle one half way.
    const auto between = [](double part) {
      const bool late = part > 0.5;
      const QColor from = Colors::of(late ? Colors::PlayedMiddleColor
                                          : Colors::PlayedStartColor);
      const QColor to =
          Colors::of(late ? Colors::PlayedEndColor : Colors::PlayedMiddleColor);
      const double way = late ? part * 2 - 1 : part * 2;
      const auto mix = [way](int a, int b) {
        return qRound(a + (b - a) * way);
      };
      return QColor(mix(from.red(), to.red()), mix(from.green(), to.green()),
                    mix(from.blue(), to.blue()));
    };
    for (const double part : {0.05, 0.5, 0.85}) {
      QVERIFY2(near(at(part), between(part)), qPrintable(at(part).name()));
    }
  }
};

QTEST_MAIN(TestUiSeekBar)
#include "tst_ui_seekbar.moc"

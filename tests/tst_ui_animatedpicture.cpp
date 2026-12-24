// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QLatin1String>
#include <QList>
#include <QPoint>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <algorithm>
#include <cstdlib>

#include "homefeed.h"
#include "homeitems.h"
#include "homestream.h"
#include "mediakind.h"
#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// spin.gif (tests/data/images/make.py): three 64 × 64 frames of 100 ms,
// red; red with a green top-left corner; blue.
const QColor kRed(220, 30, 30);
const QColor kGreen(30, 200, 30);
const QColor kBlue(30, 30, 220);

QUrl fixture(const char* name) {
  return QUrl::fromLocalFile(QStringLiteral(TESTS_DATA_DIR "/images/") +
                             QString::fromLatin1(name));
}

// One AnimatedPicture at the window's top-left corner, 64 × 64.
const QByteArray kOne =
    "import QtQuick\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    required property url gif\n"
    "    AnimatedPicture {\n"
    "        objectName: \"picture\"\n"
    "        width: 64\n"
    "        height: 64\n"
    "        source: parent.gif\n"
    "    }\n"
    "}\n";

// Six of them in a row, 40 × 40 each.
const QByteArray kSix =
    "import QtQuick\n"
    "import io.qt.filenameprovider\n"
    "Row {\n"
    "    id: row\n"
    "    required property url gif\n"
    "    Repeater {\n"
    "        model: 6\n"
    "        AnimatedPicture {\n"
    "            required property int index\n"
    "            objectName: \"picture\" + index\n"
    "            width: 40\n"
    "            height: 40\n"
    "            source: row.gif\n"
    "        }\n"
    "    }\n"
    "}\n";

// The home screen's masonry, two columns.
const QByteArray kMasonry =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "HomeMasonry {\n"
    "    objectName: \"masonry\"\n"
    "    width: 360\n"
    "    height: 802\n"
    "    fixedColumns: 2\n"
    "}\n";

bool near(const QColor& a, const QColor& b) {
  return std::abs(a.red() - b.red()) <= 8 &&
         std::abs(a.green() - b.green()) <= 8 &&
         std::abs(a.blue() - b.blue()) <= 8;
}

// The window's colour at the item's point (x, y).
QColor colorAt(UiHarness& ui, QQuickItem* item, int x, int y) {
  const QImage shot = ui.view().grabWindow();
  const qreal ratio = shot.devicePixelRatio();
  const QPointF at = item->mapToScene(QPointF(x, y));
  return shot.pixelColor(QPoint(static_cast<int>(at.x() * ratio),
                                static_cast<int>(at.y() * ratio)));
}

int playingCount(UiHarness& ui) {
  int count = 0;
  for (int n = 0; n < 6; ++n) {
    QQuickItem* picture = ui.find(QStringLiteral("picture%1").arg(n));
    if (picture != nullptr && picture->property("playing").toBool()) ++count;
  }
  return count;
}

// The visible masonry tiles in item, top to bottom.
void collect(QQuickItem* item, QList<QQuickItem*>& found) {
  const QList<QQuickItem*> children = item->childItems();
  for (QQuickItem* child : children) {
    if (child->objectName() == QLatin1String("masonryTile") &&
        child->isVisible()) {
      found.append(child);
    }
    collect(child, found);
  }
}

}  // namespace

// An animated picture's frames, decoded by owl::image on a worker, as the
// tiles show a GIF moving (the user, 2026-12-16: "faz o gif rodar na
// thumbnail").
class TestUiAnimatedPicture : public QObject {
  Q_OBJECT

 private slots:
  // The player's (MovingPicture): held, it stays on its frame; let go, it
  // moves on; another picture starts moving.
  void thePlayersPauses() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* picture =
        ui.load(QStringLiteral("Ui"), QStringLiteral("MovingPicture"),
                {{QStringLiteral("source"), fixture("spin.gif")}});
    QVERIFY(picture);
    const auto frame = [picture] {
      return picture->property("currentFrame").toInt();
    };
    QTRY_VERIFY(frame() > 0);
    QString icon;
    QMetaObject::invokeMethod(picture, "toggle", Q_RETURN_ARG(QString, icon));
    QCOMPARE(icon, QStringLiteral("pause"));
    const int held = frame();
    for (int look = 0; look < 5; ++look) {
      QTest::qWait(60);  // A frame is 100 ms: three would have passed.
      QCOMPARE(frame(), held);
    }
    QMetaObject::invokeMethod(picture, "toggle", Q_RETURN_ARG(QString, icon));
    QCOMPARE(icon, QStringLiteral("play"));
    QTRY_VERIFY(frame() != held);
    QMetaObject::invokeMethod(picture, "toggle", Q_RETURN_ARG(QString, icon));
    QVERIFY(picture->property("paused").toBool());
    picture->setProperty("source", QUrl());
    QVERIFY(!picture->property("paused").toBool());
  }

  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // The GIF goes through its three frames, and again.
  void plays() {
    UiHarness ui;
    QVERIFY(
        ui.loadInline(kOne, {{QStringLiteral("gif"), fixture("spin.gif")}}));
    QQuickItem* picture = ui.find(QStringLiteral("picture"));
    QVERIFY(picture);
    QTRY_VERIFY(picture->property("ready").toBool());
    QCOMPARE(picture->property("imageSize").toSize(), QSize(64, 64));
    QTRY_VERIFY(near(colorAt(ui, picture, 10, 10), kGreen));
    QTRY_VERIFY(near(colorAt(ui, picture, 10, 10), kBlue));
    QTRY_VERIFY(near(colorAt(ui, picture, 10, 10), kRed));
    QTRY_VERIFY(near(colorAt(ui, picture, 10, 10), kGreen));
    ui.shot(QStringLiteral("playing"));
  }

  // Paused, the frame stays; let go, it moves on.
  void pauses() {
    UiHarness ui;
    QVERIFY(
        ui.loadInline(kOne, {{QStringLiteral("gif"), fixture("spin.gif")}}));
    QQuickItem* picture = ui.find(QStringLiteral("picture"));
    QVERIFY(picture);
    QTRY_VERIFY(near(colorAt(ui, picture, 10, 10), kBlue));
    picture->setProperty("paused", true);
    QVERIFY(!picture->property("playing").toBool());
    const QColor kept = colorAt(ui, picture, 10, 10);
    // Three frames' time: a playing GIF would have moved on.
    QTest::qWait(350);
    QCOMPARE(colorAt(ui, picture, 10, 10), kept);
    picture->setProperty("paused", false);
    QTRY_VERIFY(colorAt(ui, picture, 10, 10) != kept);
  }

  // A still picture has no frames to play: nothing is drawn over what is
  // under it (a tile's thumbnail).
  void stillIsNotPlayed() {
    UiHarness ui;
    QVERIFY(
        ui.loadInline(kOne, {{QStringLiteral("gif"), fixture("still.gif")}}));
    QQuickItem* picture = ui.find(QStringLiteral("picture"));
    QVERIFY(picture);
    QTRY_VERIFY(picture->property("failed").toBool());
    QVERIFY(!picture->property("ready").toBool());
    QVERIFY(!picture->property("playing").toBool());
  }

  // Four play at once, as the Image Board Helper's covers (a phone decodes
  // so many); the next waits for one to stop.
  void fewPlayAtOnce() {
    UiHarness ui;
    QVERIFY(
        ui.loadInline(kSix, {{QStringLiteral("gif"), fixture("spin.gif")}}));
    QTRY_COMPARE(playingCount(ui), 4);
    QQuickItem* last = ui.find(QStringLiteral("picture5"));
    QVERIFY(last);
    QVERIFY(!last->property("playing").toBool());
    // Two stop: the two waiting start.
    ui.find(QStringLiteral("picture0"))->setProperty("source", QUrl());
    ui.find(QStringLiteral("picture1"))->setProperty("paused", true);
    QTRY_VERIFY(last->property("playing").toBool());
    QCOMPARE(playingCount(ui), 4);
  }

  // A GIF in the masonry moves in its tile; a video's tile has none.
  void movesInTheMasonry() {
    owl::core::Preferences prefs{nullptr};
    owl::library::home::HomeFeed feed;
    owl::library::home::HomeStream stream;
    QList<owl::library::home::HomeItem> items;
    for (const char* name : {"spin.gif", "clip.mp4"}) {
      owl::library::home::HomeItem item;
      item.source = name[0] == 's'
                        ? fixture(name)
                        : QUrl::fromLocalFile(QStringLiteral("/m/clip.mp4"));
      item.name = QString::fromLatin1(name);
      item.aspect = 1;
      item.kind = name[0] == 's' ? owl::media::formats::ItemKind::Image
                                 : owl::media::formats::ItemKind::Video;
      items.append(item);
    }
    stream.setItems(items);
    UiHarness ui;
    QQuickItem* root = ui.loadInline(
        kMasonry, {{QStringLiteral("feed"), QVariant::fromValue(&feed)},
                   {QStringLiteral("stream"), QVariant::fromValue(&stream)}});
    QVERIFY(root);
    QList<QQuickItem*> tiles;
    QTRY_VERIFY((tiles.clear(), collect(root, tiles), tiles.size() == 2));
    std::ranges::sort(tiles, [](const QQuickItem* a, const QQuickItem* b) {
      return a->x() < b->x();
    });
    QQuickItem* gif =
        tiles.at(0)->findChild<QQuickItem*>(QStringLiteral("animatedPicture"));
    QVERIFY(gif);
    QTRY_VERIFY(gif->property("playing").toBool());
    QTRY_VERIFY(gif->property("ready").toBool());
    // Past the square that ticks it (PickBox), in the corner's green still.
    QTRY_VERIFY(near(colorAt(ui, gif, 50, 50), kGreen));
    QTRY_VERIFY(near(colorAt(ui, gif, 50, 50), kBlue));
    ui.shot(QStringLiteral("masonry-gif"));
    QQuickItem* video =
        tiles.at(1)->findChild<QQuickItem*>(QStringLiteral("animatedPicture"));
    QVERIFY(video == nullptr || !video->property("playing").toBool());
    // Bare (the eye) still moves: only what is over the picture goes.
    feed.setProperty("bare", true);
    QTRY_VERIFY(near(colorAt(ui, gif, 10, 10), kGreen));
  }
};

QTEST_MAIN(TestUiAnimatedPicture)
#include "tst_ui_animatedpicture.moc"

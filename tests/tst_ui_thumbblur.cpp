// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QPointF>
#include <QQmlEngine>
#include <QQmlProperty>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QRectF>
#include <QSize>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <algorithm>
#include <cstdlib>

#include "emojinames.h"
#include "homeitems.h"
#include "mediakind.h"
#include "preferences.h"
#include "scenepreview_stub.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

namespace ItemKind = owl::media::formats::ItemKind;

// Four vertical bands, black and white: whatever the size it is shown at,
// their edges are as sharp as a picture gets.
class BandsProvider : public QQuickImageProvider {
 public:
  BandsProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
  QImage requestImage(const QString& /*id*/, QSize* size,
                      const QSize& /*requested*/) override {
    constexpr int kSide = 640;
    constexpr int kBand = kSide / 4;
    QImage image(kSide, kSide, QImage::Format_RGB32);
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        image.setPixelColor(x, y, (x / kBand) % 2 != 0 ? Qt::white : Qt::black);
      }
    }
    if (size != nullptr) *size = image.size();
    return image;
  }
};

const QUrl kBands(QStringLiteral("image://bands/1"));

// One of the home screen's views of a medium, named "tile".
QByteArray sceneOf(const QByteArray& type) {
  return "import QtQuick\n"
         "import Ui\n"
         "import io.qt.filenameprovider\n"
         "Item {\n"
         "    id: scene\n"
         "    required property homeItem medium\n"
         "    " +
         type +
         " {\n"
         "        objectName: \"tile\"\n"
         "        item: scene.medium\n"
         "    }\n"
         "}\n";
}

owl::library::home::HomeItem medium(ItemKind::Kind kind) {
  owl::library::home::HomeItem item;
  item.source = QUrl(QStringLiteral("file:///m/none"));
  item.name = QStringLiteral("none");
  item.thumbnail = kBands;
  item.aspect = 1;
  item.kind = kind;
  return item;
}

// The sharpest edge frame shows: the largest step in brightness, 0 to 255,
// from one pixel to the next. Looked for in a stretch of its middle row right
// of its centre, where nothing is written over it and one band ends. -1 with
// no frame.
int sharpestIn(UiHarness& ui, const QQuickItem* frame) {
  if (frame == nullptr) return -1;
  const QImage shot = ui.view().grabWindow();
  const qreal ratio = shot.devicePixelRatio();
  const QRectF at = frame->mapRectToScene(QRectF(
      frame->width() * 0.6, frame->height() / 2, frame->width() * 0.3, 1));
  const int y = static_cast<int>(at.top() * ratio);
  int most = 0;
  for (int x = static_cast<int>(at.left() * ratio) + 1;
       x < static_cast<int>(at.right() * ratio); ++x) {
    most = std::max(
        most, std::abs(qGray(shot.pixel(x, y)) - qGray(shot.pixel(x - 1, y))));
  }
  return most;
}

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  UiHarness ui{QSize(360, 400)};
  QQuickItem* tile = nullptr;

  Scene() {
    prefs.setBlurThumbs(false);
    ui.view().engine()->addImageProvider(QStringLiteral("bands"),
                                         new BandsProvider);
  }
  ~Scene() { prefs.setBlurThumbs(false); }
  Scene(const Scene&) = delete;
  Scene& operator=(const Scene&) = delete;

  bool open(const QByteArray& type, const owl::library::home::HomeItem& item) {
    if (!ui.loadInline(sceneOf(type), {{QStringLiteral("medium"),
                                        QVariant::fromValue(item)}})) {
      return false;
    }
    tile = ui.find(QStringLiteral("tile"));
    return tile != nullptr;
  }

  int sharpest() {
    return sharpestIn(ui, UiHarness::inside(tile, QStringLiteral("thumbBlur")));
  }
};

// The player's veil over a picture, as over its video.
const QByteArray kVeil =
    "import QtQuick\n"
    "import Ui\n"
    "Item {\n"
    "    property alias idle: veil.idle\n"
    "    Image {\n"
    "        id: picture\n"
    "        width: 240\n"
    "        height: 240\n"
    "        source: \"image://bands/1\"\n"
    "    }\n"
    "    BlurVeil {\n"
    "        id: veil\n"
    "        objectName: \"veil\"\n"
    "        anchors.fill: picture\n"
    "        backdrop: picture\n"
    "    }\n"
    "}\n";

// The player's stage, with nothing in it.
const QByteArray kStage =
    "import QtQuick\n"
    "import QtMultimedia\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Item {\n"
    "    property alias covered: stage.covered\n"
    "    MediaPlayer { id: mediaPlayer }\n"
    "    PlayerSession { id: session; player: mediaPlayer }\n"
    "    VideoStage {\n"
    "        id: stage\n"
    "        objectName: \"stage\"\n"
    "        width: 360\n"
    "        height: 400\n"
    "        player: session\n"
    "    }\n"
    "}\n";

// An edge of the bands as they are, and the most a step of the blurred ones
// may be (a band's 255 spread over an eighth of the smallest frame).
constexpr int kSharp = 150;
constexpr int kSoft = 60;

bool blurs(QQuickItem* item) {
  return item != nullptr &&
         QQmlProperty::read(item, QStringLiteral("layer.enabled")).toBool();
}

}  // namespace

// `blur on` (the user, 2026-12-26: "Adiciona um comando blur on/off para
// borrar as thumbs"): no thumbnail shows what is in it, live, and `blur off`
// brings them back.
class TestUiThumbBlur : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void everyViewBlursAndComesBack_data() {
    QTest::addColumn<QByteArray>("type");
    QTest::newRow("masonry") << QByteArray("HomeMasonryTile");
    QTest::newRow("grid") << QByteArray("HomeTile");
    QTest::newRow("line") << QByteArray("HomeLine");
  }
  void everyViewBlursAndComesBack() {
    QFETCH(const QByteArray, type);
    Scene scene;
    QVERIFY(scene.open(type, medium(ItemKind::Video)));
    scene.tile->setWidth(240);
    if (type == "HomeMasonryTile") scene.tile->setHeight(240);
    QTRY_VERIFY(scene.sharpest() > kSharp);
    scene.prefs.setBlurThumbs(true);
    QTRY_VERIFY(scene.sharpest() >= 0 && scene.sharpest() < kSoft);
    scene.ui.shot(QStringLiteral("blurred"));  // Its name in emoji too.
    scene.prefs.setBlurThumbs(false);
    QTRY_VERIFY(scene.sharpest() > kSharp);
  }

  // What a tile shows over its thumbnail is the file itself: the one-column
  // feed's original, a moving GIF, a comic's strips. None of it is left.
  void theFileOverTheThumbnailGoesToo() {
    Scene scene;
    owl::library::home::HomeItem picture = medium(ItemKind::Image);
    picture.source = kBands;
    QVERIFY(scene.open("HomeMasonryTile", picture));
    scene.tile->setWidth(240);
    scene.tile->setHeight(240);
    scene.tile->setProperty("original", true);
    QQuickItem* original =
        UiHarness::inside(scene.tile, QStringLiteral("originalPicture"));
    QQuickItem* moving =
        UiHarness::inside(scene.tile, QStringLiteral("animatedPicture"));
    QVERIFY(original);
    QVERIFY(moving);
    QTRY_VERIFY(original->isVisible());
    QCOMPARE(moving->property("source").toUrl(), kBands);
    scene.prefs.setBlurThumbs(true);
    QTRY_VERIFY(!original->isVisible());
    QVERIFY(moving->property("source").toUrl().isEmpty());
    QTRY_VERIFY(scene.sharpest() >= 0 && scene.sharpest() < kSoft);
    scene.prefs.setBlurThumbs(false);
    QTRY_VERIFY(original->isVisible());
  }

  void aComicsStripsGoToo() {
    Scene scene;
    owl::library::home::HomeItem comic = medium(ItemKind::Image);
    comic.aspect = 0.25;
    QVERIFY(scene.open("HomeMasonryTile", comic));
    QQuickItem* strips =
        UiHarness::inside(scene.tile, QStringLiteral("longPicture"));
    QVERIFY(strips);
    QCOMPARE(strips->property("picture").toUrl(), comic.source);
    scene.prefs.setBlurThumbs(true);
    QVERIFY(strips->property("picture").toUrl().isEmpty());
  }

  // The grid's GIF too.
  void theGridsGifStops() {
    Scene scene;
    QVERIFY(scene.open("HomeTile", medium(ItemKind::Image)));
    QQuickItem* moving =
        UiHarness::inside(scene.tile, QStringLiteral("animatedPicture"));
    QVERIFY(moving);
    QVERIFY(!moving->property("source").toUrl().isEmpty());
    scene.prefs.setBlurThumbs(true);
    QVERIFY(moving->property("source").toUrl().isEmpty());
  }

  // The names are emoji meanwhile (the user, 2026-12-26: "borra os nomes dos
  // arquivos também subistitui por emojis"), the same ones each time, and
  // themselves again after.
  void theNamesAreEmoji_data() {
    QTest::addColumn<QByteArray>("type");
    QTest::addColumn<QString>("label");
    QTest::newRow("masonry")
        << QByteArray("HomeMasonryTile") << QStringLiteral("tileName");
    QTest::newRow("grid") << QByteArray("HomeTile")
                          << QStringLiteral("homeTileName");
    QTest::newRow("line") << QByteArray("HomeLine")
                          << QStringLiteral("homeLineName");
  }
  void theNamesAreEmoji() {
    QFETCH(const QByteArray, type);
    QFETCH(const QString, label);
    Scene scene;
    owl::library::home::HomeItem item = medium(ItemKind::Video);
    item.name = QStringLiteral("holiday.mp4");
    QVERIFY(scene.open(type, item));
    QQuickItem* name = UiHarness::inside(scene.tile, label);
    QVERIFY(name);
    QCOMPARE(name->property("text").toString(), item.name);
    scene.prefs.setBlurThumbs(true);
    QCOMPARE(name->property("text").toString(),
             owl::presentation::ui::emojiName(item.name));
    scene.prefs.setBlurThumbs(false);
    QCOMPARE(name->property("text").toString(), item.name);
  }

  // The drawers' tiles and lines too.
  void theDrawersNamesAreEmoji_data() {
    QTest::addColumn<QString>("type");
    QTest::addColumn<QString>("label");
    QTest::newRow("tile") << QStringLiteral("MediaTile")
                          << QStringLiteral("tileLabel");
    QTest::newRow("line") << QStringLiteral("MediaLine")
                          << QStringLiteral("lineLabel");
  }
  void theDrawersNamesAreEmoji() {
    QFETCH(const QString, type);
    QFETCH(const QString, label);
    owl::core::Preferences prefs(nullptr);
    prefs.setBlurThumbs(true);
    UiHarness ui;
    const QString name = QStringLiteral("holiday.mp4");
    QQuickItem* entry =
        ui.load(QStringLiteral("Ui"), type, {{QStringLiteral("label"), name}});
    QVERIFY(entry);
    QQuickItem* shown = UiHarness::inside(entry, label);
    QVERIFY(shown);
    QCOMPARE(shown->property("text").toString(),
             owl::presentation::ui::emojiName(name));
    prefs.setBlurThumbs(false);
    QCOMPARE(shown->property("text").toString(), name);
  }

  // The player's: what plays is drawn as ever, and a veil in front of it
  // hides it (the user, 2026-12-26: "deixa a mesma renderização do vídeo, só
  // coloca um efeito de borrado na frente"). Under Home it copies nothing.
  void theVeilHidesWhatIsUnderIt() {
    Scene scene;
    QQuickItem* root = scene.ui.loadInline(kVeil, {});
    QVERIFY(root);
    QQuickItem* veil = scene.ui.find(QStringLiteral("veil"));
    QVERIFY(veil);
    QVERIFY(!veil->isVisible());
    QTRY_VERIFY(sharpestIn(scene.ui, veil) > kSharp);
    scene.prefs.setBlurThumbs(true);
    QVERIFY(veil->isVisible());
    QTRY_VERIFY(sharpestIn(scene.ui, veil) < kSoft);
    scene.ui.shot(QStringLiteral("veil"));
    root->setProperty("idle", true);
    QVERIFY(!veil->isVisible());
    root->setProperty("idle", false);
    QVERIFY(veil->isVisible());
    scene.prefs.setBlurThumbs(false);
    QTRY_VERIFY(sharpestIn(scene.ui, veil) > kSharp);
  }

  // The stage has it, over the video and under what the player adds.
  void theStageIsVeiled() {
    Scene scene;
    QQuickItem* root = scene.ui.loadInline(kStage, {});
    QVERIFY(root);
    QQuickItem* stage = scene.ui.find(QStringLiteral("stage"));
    QVERIFY(stage);
    QQuickItem* veil = UiHarness::inside(stage, QStringLiteral("stageVeil"));
    QQuickItem* content =
        UiHarness::inside(stage, QStringLiteral("stageContent"));
    QVERIFY(veil && content);
    const QList<QQuickItem*> order = stage->childItems();
    QVERIFY(order.indexOf(veil) > order.indexOf(content));
    QCOMPARE(veil->size(), stage->size());
    QVERIFY(!veil->isVisible());
    scene.prefs.setBlurThumbs(true);
    QVERIFY(veil->isVisible());
    // No long picture shows: nothing to veil there.
    QVERIFY(
        !UiHarness::inside(stage, QStringLiteral("comicVeil"))->isVisible());
    root->setProperty("covered", true);
    QVERIFY(!veil->isVisible());
  }

  // Held, the video plays in the thumbnail's place, and leaves its last
  // picture there: both inside what is blurred.
  void aHeldVideoIsBlurredToo() {
    Scene scene;
    scene.prefs.setBlurThumbs(true);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    QVERIFY(scene.open("HomeMasonryTile", medium(ItemKind::Video)));
    scene.tile->setWidth(240);
    scene.tile->setHeight(240);
    scene.tile->setProperty("preview", QVariant::fromValue(&preview));
    QQuickItem* frame =
        UiHarness::inside(scene.tile, QStringLiteral("thumbBlur"));
    QVERIFY(blurs(frame));
    scene.ui.press(scene.tile);
    scene.ui.keep(400);  // Past the 200 ms hold.
    QTRY_COMPARE(preview.starts, 1);
    QTRY_VERIFY(
        UiHarness::inside(scene.tile, QStringLiteral("playingPreview")));
    QQuickItem* played =
        UiHarness::inside(scene.tile, QStringLiteral("playingPreview"));
    QVERIFY(frame->isAncestorOf(played));
    QVERIFY(frame->isAncestorOf(
        UiHarness::inside(scene.tile, QStringLiteral("liftedFrame"))));
    scene.ui.lift();
    QTRY_COMPARE(preview.stops, 1);
  }
};

QTEST_MAIN(TestUiThumbBlur)
#include "tst_ui_thumbblur.moc"

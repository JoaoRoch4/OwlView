// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDir>
#include <QHash>
#include <QImage>
#include <QList>
#include <QPointF>
#include <QQmlEngine>
#include <QQuickAsyncImageProvider>
#include <QQuickImageProvider>
#include <QQuickImageResponse>
#include <QQuickItem>
#include <QSet>
#include <QSize>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <utility>

#include "preferences.h"
#include "previewrub.h"
#include "scenepreview_stub.h"
#include "thumbservice_stub.h"
#include "uiharness.h"

namespace {

// A sideways row of thumbnails, as the home screen's (HomeRow): 300 dp
// cards, the first at the left.
const QByteArray kRow =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "ListView {\n"
    "    id: row\n"
    "    required property ScenePreview preview\n"
    "    objectName: \"row\"\n"
    "    height: 200\n"
    "    orientation: ListView.Horizontal\n"
    "    spacing: 8\n"
    "    model: 4\n"
    "    delegate: SceneThumbnail {\n"
    "        required property int index\n"
    "        objectName: \"thumb\" + index\n"
    "        width: 300\n"
    "        height: 200\n"
    "        source: \"file:///m/v\" + index + \".mp4\"\n"
    "        thumbnail: \"\"\n"
    "        preview: row.preview\n"
    "    }\n"
    "}\n";

// A drawer's list: 100 dp frames down a 400 dp screen, one more screen of
// them made ready below it (cacheBuffer, as TileView's), each picture still
// loading.
const QByteArray kList =
    "import QtQuick\n"
    "import Ui\n"
    "ListView {\n"
    "    objectName: \"list\"\n"
    "    width: 360\n"
    "    height: 400\n"
    "    cacheBuffer: height\n"
    "    model: 30\n"
    "    delegate: SceneThumbnail {\n"
    "        required property int index\n"
    "        objectName: \"thumb\" + index\n"
    "        width: 360\n"
    "        height: 100\n"
    "        source: \"file:///m/v\" + index + \".mp4\"\n"
    "        thumbnail: \"image://pending/\" + index\n"
    "    }\n"
    "}\n";

// kList, longer, with kAhead + 1 screens of frames made ready below
// (cacheBuffer): more than the screens ahead the frames ask for.
const QByteArray kFarList =
    "import QtQuick\n"
    "import Ui\n"
    "ListView {\n"
    "    objectName: \"list\"\n"
    "    width: 360\n"
    "    height: 400\n"
    "    cacheBuffer: height * 4\n"
    "    model: 80\n"
    "    delegate: SceneThumbnail {\n"
    "        required property int index\n"
    "        objectName: \"thumb\" + index\n"
    "        width: 360\n"
    "        height: 100\n"
    "        source: \"file:///m/v\" + index + \".mp4\"\n"
    "        thumbnail: \"image://pending/\" + index\n"
    "    }\n"
    "}\n";

// kList with pictures that come at once and the app's own keeping
// (Config.listScreensKept): what a list holds made, and so its pictures.
const QByteArray kKeptList =
    "import QtQuick\n"
    "import Ui\n"
    "import Config\n"
    "ListView {\n"
    "    objectName: \"list\"\n"
    "    width: 360\n"
    "    height: 400\n"
    "    cacheBuffer: height * Config.listScreensKept\n"
    "    model: 80\n"
    "    delegate: SceneThumbnail {\n"
    "        required property int index\n"
    "        objectName: \"thumb\" + index\n"
    "        width: 360\n"
    "        height: 100\n"
    "        source: \"file:///m/v\" + index + \".mp4\"\n"
    "        thumbnail: \"image://ready/\" + index\n"
    "    }\n"
    "}\n";

constexpr int kFrame = 100;   // kList's frame height.
constexpr int kScreen = 400;  // And the list's.
// Screens each way that ask for their pictures (Config.thumbScreensAhead):
// a third since 2026-12-20 (the user: "carrega menos thumbnail ... só 1/4
// de página ou 1/3").
constexpr double kAhead = 1.0 / 3;

// A picture that never comes (ThumbService's decoding thread, busy).
class PendingResponse : public QQuickImageResponse {
 public:
  QQuickTextureFactory* textureFactory() const override { return nullptr; }
  void cancel() override { emit finished(); }
};

class PendingProvider : public QQuickAsyncImageProvider {
 public:
  QQuickImageResponse* requestImageResponse(const QString& /*id*/,
                                            const QSize& /*size*/) override {
    return new PendingResponse;
  }
};

// What the frames asked the provider for, and what they gave up: "ask
// <frame>" and "drop <frame>", in order.
QStringList& providerCalls() {
  static QStringList calls;
  return calls;
}

// A picture that never comes, telling providerCalls() its request and its
// cancel.
class CountedResponse : public QQuickImageResponse {
 public:
  explicit CountedResponse(QString frame) : frame_(std::move(frame)) {}
  QQuickTextureFactory* textureFactory() const override { return nullptr; }
  void cancel() override {
    providerCalls().append(QStringLiteral("drop ") + frame_);
    emit finished();
  }

 private:
  QString frame_;
};

class CountedProvider : public QQuickAsyncImageProvider {
 public:
  QQuickImageResponse* requestImageResponse(const QString& id,
                                            const QSize& /*size*/) override {
    providerCalls().append(QStringLiteral("ask ") + id);
    return new CountedResponse(id);
  }
};

// A picture that comes at once (a page already on disk), telling
// providerCalls() each request.
class ReadyProvider : public QQuickImageProvider {
 public:
  ReadyProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
  QImage requestImage(const QString& id, QSize* size,
                      const QSize& /*requested*/) override {
    providerCalls().append(QStringLiteral("ask ") + id);
    QImage image(8, 8, QImage::Format_RGBA8888);
    image.fill(Qt::darkCyan);
    if (size != nullptr) *size = image.size();
    return image;
  }
};

// How many times each frame asked providerCalls() for its picture.
QHash<int, int> asksPerFrame() {
  QHash<int, int> asks;
  for (const QString& line : std::as_const(providerCalls())) {
    if (line.startsWith(QStringLiteral("ask ")))
      ++asks[line.section(u' ', 1).toInt()];
  }
  return asks;
}

// The frames providerCalls() names after call ("ask" or "drop").
QSet<int> providerFrames(const QString& call) {
  QSet<int> frames;
  for (const QString& line : std::as_const(providerCalls())) {
    if (line.startsWith(call + u' '))
      frames.insert(line.section(u' ', 1).toInt());
  }
  return frames;
}

// The frames each call names, in order: thumbScreenCalls() as indexes.
QList<int> framesOf(const QString& call) {
  QList<int> frames;
  const QString prefix = call + QStringLiteral(" image://pending/");
  for (const QString& line :
       std::as_const(owl::media::thumbs::thumbScreenCalls())) {
    if (line.startsWith(prefix)) frames.append(line.mid(prefix.size()).toInt());
  }
  return frames;
}

// The frames raised and not lowered since.
QSet<int> raisedNow() {
  QSet<int> raised;
  const QString prefix = QStringLiteral("image://pending/");
  for (const QString& line :
       std::as_const(owl::media::thumbs::thumbScreenCalls())) {
    const int frame = line.mid(line.indexOf(prefix) + prefix.size()).toInt();
    if (line.startsWith(QStringLiteral("raise"))) {
      raised.insert(frame);
    } else {
      raised.remove(frame);
    }
  }
  return raised;
}

// The frames inside the list's screen, scrolled to content_y.
QSet<int> onScreen(qreal content_y) {
  QSet<int> frames;
  for (int frame = 0; frame * kFrame < content_y + kScreen; ++frame) {
    if ((frame + 1) * kFrame > content_y) frames.insert(frame);
  }
  return frames;
}

// The frames that are on screen or within kAhead screens of it, above or
// below.
QSet<int> nearScreen(qreal content_y) {
  QSet<int> frames;
  for (int frame = 0; frame * kFrame < content_y + (kAhead + 1) * kScreen;
       ++frame) {
    if ((frame + 1) * kFrame > content_y - (kAhead * kScreen)) {
      frames.insert(frame);
    }
  }
  return frames;
}

owl::media::thumbs::PreviewRub* rubOf(QQuickItem* thumb) {
  return thumb ? thumb->findChild<owl::media::thumbs::PreviewRub*>(
                     QStringLiteral("previewRub"))
               : nullptr;
}

}  // namespace

// A thumbnail held, the Image Board Helper's way (the user's request of
// 2026-11-16): the hold plays the video, and sliding the finger then moves
// it by how far it slides; the row around doesn't scroll from under it.
class TestUiSceneThumbnail : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
  }

  // Held, the video plays; slid to the right on a 60 s video, the finger's
  // way to the card's right edge is the rest of the video (the user's
  // request of 2026-11-18): 62.5 of the 137.5 px left from where the slide
  // started (162.5, past the tremble), about 27 s; the row still where it
  // was; lifted, it stops, and the place is kept for the player.
  void holdThenSlideMovesTheVideo() {
    // The app's singleton (SceneThumbnail reads it).
    owl::core::Preferences prefs(nullptr);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    UiHarness ui;
    QQuickItem* row = ui.loadInline(
        kRow, {{QStringLiteral("preview"), QVariant::fromValue(&preview)}});
    QVERIFY(row);
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    QQuickItem* thumb = ui.find(QStringLiteral("thumb0"));
    ui.press(thumb);
    ui.keep(400);  // Past the 200 ms hold.
    QTRY_COMPARE(preview.starts, 1);
    QCOMPARE(preview.source(), QUrl(QStringLiteral("file:///m/v0.mp4")));
    QVERIFY(preview.playing());
    owl::media::thumbs::PreviewRub* rub = rubOf(thumb);
    QVERIFY(rub);
    rub->setDuration(60'000);  // The test's file doesn't exist.
    ui.slide(QPointF(75, 0));
    QVERIFY(rub->active());
    QVERIFY2(rub->target() > 25'000 && rub->target() <= 30'000,
             qPrintable(QString::number(rub->target())));
    QCOMPARE(row->property("contentX").toReal(), 0.0);
    QCOMPARE(preview.stops, 0);  // The preview goes on under the finger.
    const qint64 target = rub->target();
    ui.lift();
    QTRY_COMPARE(preview.stops, 1);
    QVERIFY(!rub->active());
    QCOMPARE(preview.keeps, 1);
    QCOMPARE(preview.kept_source, QUrl(QStringLiteral("file:///m/v0.mp4")));
    QCOMPARE(preview.kept_ms, target);
  }

  // From anywhere on the card, the finger reaches the end at its right
  // edge, whatever the video's length.
  void theRightEdgeIsTheEnd() {
    owl::core::Preferences prefs(nullptr);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    UiHarness ui;
    QVERIFY(ui.loadInline(
        kRow, {{QStringLiteral("preview"), QVariant::fromValue(&preview)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    QQuickItem* thumb = ui.find(QStringLiteral("thumb0"));
    ui.press(thumb);
    ui.keep(400);
    QTRY_COMPARE(preview.starts, 1);
    owl::media::thumbs::PreviewRub* rub = rubOf(thumb);
    QVERIFY(rub);
    rub->setDuration(3'600'000);  // An hour.
    ui.slide(QPointF(149, 0));    // To the card's last pixel.
    QVERIFY2(rub->target() > 3'500'000,
             qPrintable(QString::number(rub->target())));
    ui.lift();
    QTRY_COMPARE(preview.keeps, 1);
  }

  // A hold without a slide moves nothing: no place is kept.
  void aHoldAloneKeepsNoPlace() {
    owl::core::Preferences prefs(nullptr);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    UiHarness ui;
    QVERIFY(ui.loadInline(
        kRow, {{QStringLiteral("preview"), QVariant::fromValue(&preview)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    ui.press(ui.find(QStringLiteral("thumb0")));
    ui.keep(400);
    QTRY_COMPARE(preview.starts, 1);
    ui.lift();
    QTRY_COMPARE(preview.stops, 1);
    QCOMPARE(preview.keeps, 0);
  }

  // A place left by a hold shows as the way back to the start, with its
  // time; a tap there drops it, and is no hold (the Image Board Helper's ⏮).
  void theWayBackToTheStart() {
    owl::core::Preferences prefs(nullptr);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    UiHarness ui;
    QVERIFY(ui.loadInline(
        kRow, {{QStringLiteral("preview"), QVariant::fromValue(&preview)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    QQuickItem* thumb = ui.find(QStringLiteral("thumb0"));
    QQuickItem* back =
        UiHarness::inside(thumb, QStringLiteral("holdFromStart"));
    QVERIFY(back);
    QVERIFY(!back->isVisible());
    const QUrl source(QStringLiteral("file:///m/v0.mp4"));
    preview.liftedAt(source, 42'000);
    QTRY_VERIFY(back->isVisible());
    // Not another video's thumbnail.
    QTRY_VERIFY(ui.find(QStringLiteral("thumb1")));
    QVERIFY(!UiHarness::inside(ui.find(QStringLiteral("thumb1")),
                               QStringLiteral("holdFromStart"))
                 ->isVisible());
    // Held, it is out of the way, and the video starts there.
    ui.press(thumb);
    ui.keep(400);
    QTRY_COMPARE(preview.starts, 1);
    QVERIFY(!back->isVisible());
    QCOMPARE(thumb->property("played")
                 .value<QObject*>()
                 ->property("startAt")
                 .toReal(),
             42'000.0);
    ui.lift();
    QTRY_COMPARE(preview.stops, 1);
    // Lifted before it played: the place stays.
    QTRY_VERIFY(back->isVisible());
    // The sound's switch above it: the next hold's, and no hold itself.
    QQuickItem* sound = UiHarness::inside(thumb, QStringLiteral("holdSound"));
    QVERIFY(sound);
    QTRY_VERIFY(sound->isVisible());
    QVERIFY(!prefs.previewSound());
    ui.tap(sound);
    QTRY_VERIFY(prefs.previewSound());
    ui.tap(sound);
    QTRY_VERIFY(!prefs.previewSound());
    QCOMPARE(preview.starts, 1);
    QVERIFY(back->isVisible());
    ui.tap(back);
    QTRY_VERIFY(!back->isVisible());
    QVERIFY(!sound->isVisible());
    QCOMPARE(preview.placeOf(source), qint64{-1});
    QCOMPARE(preview.starts, 1);
  }

  // Privacy mode (the user, 2026-12-27: "não pode ter áudio nesse modo"):
  // a held video plays without sound even with Settings' sound on, and gets
  // it back once the mode is off; the sound's switch shows muted, and can't
  // be flipped while it is on.
  void privacyModeMutesThePreviews() {
    owl::core::Preferences prefs(nullptr);
    prefs.setPreviewSound(true);
    prefs.setBlurThumbs(true);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    UiHarness ui;
    QVERIFY(ui.loadInline(
        kRow, {{QStringLiteral("preview"), QVariant::fromValue(&preview)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    QQuickItem* thumb = ui.find(QStringLiteral("thumb0"));
    ui.press(thumb);
    ui.keep(400);  // Past the 200 ms hold.
    QTRY_COMPARE(preview.starts, 1);
    QObject* played = thumb->property("played").value<QObject*>();
    QVERIFY(played);
    // QML's MediaPlayer, without the test linking Qt Multimedia for it.
    QObject* media = nullptr;
    for (QObject* child : played->findChildren<QObject*>()) {
      if (child->inherits("QMediaPlayer")) media = child;
    }
    QVERIFY(media);
    QVERIFY(!media->property("audioOutput").value<QObject*>());
    prefs.setBlurThumbs(false);
    QVERIFY(!prefs.blurThumbs());
    QTRY_VERIFY(media->property("audioOutput").value<QObject*>());
    prefs.setBlurThumbs(true);
    QTRY_VERIFY(!media->property("audioOutput").value<QObject*>());
    ui.lift();
    QTRY_COMPARE(preview.stops, 1);
    // A place kept shows the switch.
    preview.liftedAt(QUrl(QStringLiteral("file:///m/v0.mp4")), 42'000);
    QQuickItem* sound = UiHarness::inside(thumb, QStringLiteral("holdSound"));
    QVERIFY(sound);
    QTRY_VERIFY(sound->isVisible());
    QVERIFY(!sound->isEnabled());
    QVERIFY(sound->property("picture").toString().endsWith(
        QLatin1String("speaker-slash.svg")));
    prefs.setBlurThumbs(false);
    QTRY_VERIFY(sound->isEnabled());
    QVERIFY(sound->property("picture").toString().endsWith(
        QLatin1String("speaker-high.svg")));
    QVERIFY(prefs.previewSound());
  }

  // The finger lifted off a playing video: the thumbnail shows its last
  // picture for as long as its place is kept, a list line's too, and the
  // cover once it is dropped (the Image Board Helper's cover).
  void theLastPictureStays() {
    owl::core::Preferences prefs(nullptr);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    UiHarness ui;
    QVERIFY(ui.loadInline(
        kRow, {{QStringLiteral("preview"), QVariant::fromValue(&preview)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    QQuickItem* thumb = ui.find(QStringLiteral("thumb0"));
    const QUrl source =
        QUrl::fromLocalFile(QStringLiteral(TESTS_DATA_DIR "/media/long.mp4"));
    thumb->setProperty("source", source);
    QQuickItem* lifted =
        UiHarness::inside(thumb, QStringLiteral("liftedFrame"));
    QVERIFY(lifted);
    QVERIFY(!lifted->isVisible());
    ui.press(thumb);
    ui.keep(400);
    QTRY_COMPARE(preview.starts, 1);
    const auto played = [thumb] {
      return thumb->property("played").value<QObject*>();
    };
    QTRY_VERIFY(played() && played()->property("shows").toBool());
    // Past HoldPlaces::kLeastMs.
    QTRY_VERIFY_WITH_TIMEOUT(played()->property("position").toReal() > 1200,
                             15'000);
    QVERIFY(!lifted->isVisible());
    ui.lift();
    QTRY_COMPARE(preview.stops, 1);
    QVERIFY(preview.placeOf(source) > 1000);
    QTRY_VERIFY(lifted->isVisible());
    QVERIFY(!preview.liftedFrame(source).isEmpty());
    ui.shot(QStringLiteral("lifted"));
    preview.forgetPlace(source);
    QTRY_VERIFY(!lifted->isVisible());
  }

  // Without the hold, a slide is the row's: it scrolls, nothing previews.
  void aQuickSlideScrollsTheRow() {
    owl::core::Preferences prefs(nullptr);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    UiHarness ui;
    QQuickItem* row = ui.loadInline(
        kRow, {{QStringLiteral("preview"), QVariant::fromValue(&preview)}});
    QVERIFY(row);
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    ui.press(ui.find(QStringLiteral("thumb0")));
    ui.slide(QPointF(-200, 0));
    ui.lift();
    QTRY_VERIFY(row->property("contentX").toReal() > 50);
    QCOMPARE(preview.starts, 0);
  }

  // The frames on screen whose pictures load go ahead of those the list
  // keeps ready below it, top to bottom (the user's request of 2026-11-18:
  // they were made from the bottom up); a scroll raises the frames that come
  // on screen and lowers those that leave it.
  void framesOnScreenAreRaisedInOrder() {
    owl::core::Preferences prefs(nullptr);  // The sound chip reads it.
    owl::media::thumbs::thumbScreenCalls().clear();
    UiHarness ui(QSize(360, kScreen));
    ui.view().engine()->addImageProvider(QStringLiteral("pending"),
                                         new PendingProvider);
    QQuickItem* list = ui.loadInline(kList, {});
    QVERIFY(list);
    QTRY_VERIFY(ui.find(QStringLiteral("thumb7")));  // The buffer is made.
    QTRY_COMPARE(framesOf(QStringLiteral("raise")), QList<int>({0, 1, 2, 3}));
    QVERIFY(framesOf(QStringLiteral("lower")).isEmpty());

    // A finger pushes the list up about two frames and rests before it
    // lifts, so it doesn't fling on.
    ui.press(ui.find(QStringLiteral("thumb2")));
    ui.slide(QPointF(0, -230));
    ui.keep(300);
    ui.lift();
    QTRY_VERIFY(!list->property("moving").toBool());
    const qreal content_y = list->property("contentY").toReal();
    QVERIFY2(content_y >= kFrame * 1.5, qPrintable(QString::number(content_y)));
    QTRY_COMPARE(raisedNow(), onScreen(content_y));
    QVERIFY(framesOf(QStringLiteral("lower")).contains(0));
    for (const int frame : framesOf(QStringLiteral("raise"))) {
      QVERIFY2(frame * kFrame < content_y + kScreen,
               qPrintable(QString::number(frame)));  // Never one off screen.
    }
  }

  // The frames on screen and kAhead screens ahead of it, above and below
  // (a third since 2026-12-20, the user: "carrega menos thumbnail ... só
  // 1/4 de página ou 1/3"; three before), ask
  // for their picture: a scroll finds them ready instead of all coming at
  // once (the user, 2026-12-14: "carrega só as thumbs visiveis", then
  // "Aumenta a quantidade de thumbs carregadas carregar de uma vez só
  // atrapalha"). The frames made ready further (cacheBuffer) ask for
  // nothing, and a frame scrolled further away before its picture came
  // gives its request up.
  void onlyFramesNearTheScreenAskForTheirPicture() {
    owl::core::Preferences prefs(nullptr);  // The sound chip reads it.
    providerCalls().clear();
    UiHarness ui(QSize(360, kScreen));
    ui.view().engine()->addImageProvider(QStringLiteral("pending"),
                                         new CountedProvider);
    QQuickItem* list = ui.loadInline(kFarList, {});
    QVERIFY(list);
    QTRY_VERIFY(ui.find(QStringLiteral("thumb19")));  // The buffer is made.
    QTRY_COMPARE(providerFrames(QStringLiteral("ask")), nearScreen(0));
    QTest::qWait(300);  // Time for a further frame to ask, if it would.
    QCOMPARE(providerFrames(QStringLiteral("ask")), nearScreen(0));

    // Pushes of about two frames each, each resting before it lifts so the
    // list doesn't fling on, until frame 0 is more than kAhead screens
    // above.
    for (int push = 0; push < 8; ++push) {
      QQuickItem* const under = ui.find(
          QStringLiteral("thumb") +
          QString::number(
              static_cast<int>(list->property("contentY").toReal()) / kFrame +
              2));
      QVERIFY(under);
      ui.press(under);
      ui.slide(QPointF(0, -230));
      ui.keep(300);
      ui.lift();
      QTRY_VERIFY(!list->property("moving").toBool());
    }
    const qreal content_y = list->property("contentY").toReal();
    QVERIFY2(content_y > kFrame + kAhead * kScreen,
             qPrintable(QString::number(content_y)));
    QTRY_VERIFY(
        providerFrames(QStringLiteral("ask")).contains(nearScreen(content_y)));
    for (const int frame : providerFrames(QStringLiteral("ask"))) {
      QVERIFY2(frame * kFrame < content_y + (kAhead + 1) * kScreen,
               qPrintable(QString::number(frame)));  // Never one further.
    }
    // Frame 0 went more than kAhead screens above still waiting: given up.
    QTRY_VERIFY(providerFrames(QStringLiteral("drop")).contains(0));
  }

  // A picture that came stays while its frame is kept (a screen each way,
  // Config.listScreensKept), past the third of a screen where frames ask:
  // scrolled back and forth near that edge, no frame asks twice (the user,
  // 2026-12-20: "toma cuidado pro app também não ficar carregando thumbnail
  // o tempo todo").
  void aPictureThatCameStaysWhileItsFrameIsKept() {
    owl::core::Preferences prefs(nullptr);  // The sound chip reads it.
    providerCalls().clear();
    UiHarness ui(QSize(360, kScreen));
    ui.view().engine()->addImageProvider(QStringLiteral("ready"),
                                         new ReadyProvider);
    QQuickItem* list = ui.loadInline(kKeptList, {});
    QVERIFY(list);
    // The app's lists keep a screen each way made.
    QCOMPARE(list->property("cacheBuffer").toInt(), kScreen);
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0"))->property("ready").toBool());

    // Pushed down about 230 px (frame 0 two thirds of a screen above, past
    // where frames ask) and back up, five times, each push resting before
    // it lifts so the list doesn't fling on.
    for (int round = 0; round < 5; ++round) {
      for (const qreal dy : {-230.0, 230.0}) {
        const int top =
            static_cast<int>(list->property("contentY").toReal()) / kFrame;
        QQuickItem* const under =
            ui.find(QStringLiteral("thumb") + QString::number(top + 2));
        QVERIFY(under);
        ui.press(under);
        ui.slide(QPointF(0, dy));
        ui.keep(300);
        ui.lift();
        QTRY_VERIFY(!list->property("moving").toBool());
        if (dy < 0) {
          QVERIFY2(list->property("contentY").toReal() > kScreen / 2,
                   qPrintable(list->property("contentY").toString()));
          QQuickItem* const first = ui.find(QStringLiteral("thumb0"));
          QVERIFY(first);  // Kept: inside a screen.
          QVERIFY(first->property("ready").toBool());
        }
      }
    }
    const QHash<int, int> asks = asksPerFrame();
    QVERIFY(!asks.isEmpty());
    for (auto it = asks.cbegin(); it != asks.cend(); ++it) {
      QVERIFY2(it.value() == 1,
               qPrintable(QStringLiteral("frame %1 asked %2 times")
                              .arg(it.key())
                              .arg(it.value())));
    }
  }

  // Held and lifted without sliding: the preview starts and ends.
  void holdAndLiftEndsThePreview() {
    owl::core::Preferences prefs(nullptr);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    UiHarness ui;
    QVERIFY(ui.loadInline(
        kRow, {{QStringLiteral("preview"), QVariant::fromValue(&preview)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    ui.press(ui.find(QStringLiteral("thumb0")));
    ui.keep(400);
    QTRY_COMPARE(preview.starts, 1);
    ui.lift();
    QTRY_COMPARE(preview.stops, 1);
  }

  // The thumbnail's own player stops where the rub left it and goes on from
  // there (the user, 2026-11-23: "o próprio player na miniatura tem que
  // parar ali também e continuar dali"): held again, the video starts at
  // the kept place, not at 00:00. Never rubbed, it starts at 00:00.
  void heldAgainGoesOnFromTheRub() {
    owl::core::Preferences prefs(nullptr);
    owl::media::thumbs::ScenePreview preview;
    preview.plays_on_start = true;
    UiHarness ui;
    QVERIFY(ui.loadInline(
        kRow, {{QStringLiteral("preview"), QVariant::fromValue(&preview)}}));
    QTRY_VERIFY(ui.find(QStringLiteral("thumb0")));
    QQuickItem* thumb = ui.find(QStringLiteral("thumb0"));
    ui.press(thumb);
    ui.keep(400);
    QTRY_COMPARE(preview.starts, 1);
    QObject* played = thumb->property("played").value<QObject*>();
    QVERIFY(played);
    QCOMPARE(played->property("startAt").toReal(), 0.0);
    owl::media::thumbs::PreviewRub* rub = rubOf(thumb);
    QVERIFY(rub);
    rub->setDuration(60'000);
    ui.slide(QPointF(75, 0));
    ui.lift();
    QTRY_COMPARE(preview.keeps, 1);
    QVERIFY(preview.kept_ms > 0);
    QCOMPARE(preview.placeOf(preview.kept_source), preview.kept_ms);

    ui.press(thumb);
    ui.keep(400);
    QTRY_COMPARE(preview.starts, 2);
    QTRY_VERIFY(thumb->property("played").value<QObject*>());
    played = thumb->property("played").value<QObject*>();
    QCOMPARE(played->property("startAt").toReal(),
             static_cast<qreal>(preview.kept_ms));
    ui.lift();
    QTRY_COMPARE(preview.stops, 2);
    QCOMPARE(preview.placeOf(QUrl(QStringLiteral("file:///m/v1.mp4"))),
             qint64{-1});
  }
};

QTEST_MAIN(TestUiSceneThumbnail)
#include "tst_ui_scenethumbnail.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QDir>
#include <QPointF>
#include <QQuickItem>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "preferences.h"
#include "previewrub.h"
#include "scenepreview_stub.h"
#include "uiharness.h"

namespace {

// A sideways row of thumbnails, as the home screen's (HomeRow): 300 dp
// cards, the first at the left.
const QByteArray kRow =
    "import QtQuick\n"
    "import MediaPlayer\n"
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

PreviewRub* rubOf(QQuickItem* thumb) {
  return thumb ? thumb->findChild<PreviewRub*>(QStringLiteral("previewRub"))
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

  // Held, the video plays; slid half a card to the right on a 60 s video,
  // about half a minute on, the row still where it was; lifted, it stops.
  void holdThenSlideMovesTheVideo() {
    // The app's singleton (SceneThumbnail reads it).
    Preferences prefs(nullptr);
    ScenePreview preview;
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
    PreviewRub* rub = rubOf(thumb);
    QVERIFY(rub);
    rub->setDuration(60'000);  // The test's file doesn't exist.
    ui.slide(QPointF(150, 0));
    QVERIFY(rub->active());
    QVERIFY2(rub->target() > 20'000 && rub->target() <= 30'000,
             qPrintable(QString::number(rub->target())));
    QCOMPARE(row->property("contentX").toReal(), 0.0);
    QCOMPARE(preview.stops, 0);  // The preview goes on under the finger.
    ui.lift();
    QTRY_COMPARE(preview.stops, 1);
    QVERIFY(!rub->active());
  }

  // Without the hold, a slide is the row's: it scrolls, nothing previews.
  void aQuickSlideScrollsTheRow() {
    Preferences prefs(nullptr);
    ScenePreview preview;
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

  // Held and lifted without sliding: the preview starts and ends.
  void holdAndLiftEndsThePreview() {
    Preferences prefs(nullptr);
    ScenePreview preview;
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
};

QTEST_MAIN(TestUiSceneThumbnail)
#include "tst_ui_scenethumbnail.moc"

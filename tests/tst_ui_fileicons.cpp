// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QPointF>
#include <QQuickItem>
#include <QString>
#include <QTest>

#include "uiharness.h"

namespace {

// Every icon a file of the lists can have, 48 dp as in a feed's tile, over a
// colour of no icon.
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "import io.qt.filenameprovider\n"
    "Rectangle {\n"
    "    width: 360\n"
    "    height: 802\n"
    "    color: \"#406030\"\n"
    "    Grid {\n"
    "        columns: 4\n"
    "        spacing: 12\n"
    "        Repeater {\n"
    "            model: [\"mp4\", \"wmv\", \"mkv\", \"mp3\", \"wav\", "
    "\"jpg\",\n"
    "                \"png\", \"gif\", \"dng\", \"svg\", \"tif\", \"ico\"]\n"
    "            Image {\n"
    "                required property int index\n"
    "                required property string modelData\n"
    "                objectName: \"icon\" + index\n"
    "                width: 48\n"
    "                height: 48\n"
    "                sourceSize: Qt.size(48, 48)\n"
    "                source: Images.fileIcon(modelData, ItemKind.None)\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "}\n";

constexpr int kIcons = 12;
constexpr int kReady = 1;  // Image.Ready

}  // namespace

// The icon of a file with no picture (the user, 2026-12-23: "Deixa
// transparente e no estilo").
class TestUiFileIcons : public QObject {
  Q_OBJECT

 private slots:
  void everyIconLoadsAndItsPageIsClear() {
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    for (int i = 0; i < kIcons; ++i) {
      const QQuickItem* icon = ui.find(QStringLiteral("icon%1").arg(i));
      QVERIFY(icon);
      QTRY_COMPARE(icon->property("status").toInt(), kReady);
    }
    ui.shot(QStringLiteral("all"));
    const QImage image = ui.view().grabWindow();
    const qreal ratio = image.devicePixelRatio();
    const QColor ground(0x40, 0x60, 0x30);
    for (int i = 0; i < kIcons; ++i) {
      const QQuickItem* icon = ui.find(QStringLiteral("icon%1").arg(i));
      const auto at = [&](qreal x, qreal y) {
        const QPointF point = icon->mapToScene(QPointF(x, y)) * ratio;
        return image.pixelColor(point.toPoint());
      };
      // Inside the page, above its symbol: what is behind shows.
      QCOMPARE(at(17, 14), ground);
      // On the page's left side: drawn.
      QVERIFY2(at(9, 30) != ground, qPrintable(icon->objectName()));
    }
  }
};

QTEST_MAIN(TestUiFileIcons)
#include "tst_ui_fileicons.moc"

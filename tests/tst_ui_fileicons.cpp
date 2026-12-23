// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QPointF>
#include <QQuickItem>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "uiharness.h"

namespace {

// Every icon a file of the lists can have, 72 dp as in a feed's tile, over a
// colour of no icon; the last with no extension to write.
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
    "                \"png\", \"gif\", \"dng\", \"svg\", \"tif\", \"ico\", "
    "\"webm\"]\n"
    "            FileIcon {\n"
    "                required property int index\n"
    "                required property string modelData\n"
    "                objectName: \"icon\" + index\n"
    "                size: 72\n"
    "                source: Images.fileIcon(modelData, ItemKind.None)\n"
    "                extension: index < 12 ? modelData : \"\"\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "}\n";

constexpr int kIcons = 12;
constexpr int kReady = 1;  // Image.Ready

}  // namespace

// The icon of a file with no picture (the user, 2026-12-23: "Deixa
// transparente e no estilo", "Escreve o nome da extensão topo assim").
class TestUiFileIcons : public QObject {
  Q_OBJECT

 private slots:
  void everyIconLoadsAndItsPageIsClear() {
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    for (int i = 0; i <= kIcons; ++i) {
      const QQuickItem* page = part(ui, i, "filePage");
      QVERIFY(page);
      QTRY_COMPARE(page->property("status").toInt(), kReady);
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
      // Inside the page, above its label: what is behind shows.
      QCOMPARE(at(24, 12), ground);
      // On the page's left side, below the label: drawn.
      QVERIFY2(at(13.5, 55) != ground, qPrintable(icon->objectName()));
    }
  }

  void theLabelSaysTheExtension() {
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    const QQuickItem* mp4 = part(ui, 0, "fileLabelText");
    QVERIFY(mp4);
    QCOMPARE(mp4->property("text").toString(), QStringLiteral("MP4"));
    // It sticks out of the page on the left, and stays on the icon.
    const QQuickItem* label = part(ui, 0, "fileLabel");
    QVERIFY(label->isVisible());
    QVERIFY(label->x() >= 0 && label->x() < 9);
    QVERIFY(label->x() + label->width() <= 72);
    // The text fits in it.
    QVERIFY(mp4->property("contentWidth").toReal() < label->width());
    // No extension: no label.
    QVERIFY(!part(ui, kIcons, "fileLabel")->isVisible());
  }

  // Painted for the theme in use, page and label, and again when it changes
  // (Icons; the user, 2026-12-23: "faz a troca de cor dos ícones agora").
  void theThemePaintsThem() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    QVERIFY(coloured(ui));
    prefs.setTheme(owl::core::Preferences::Monochrome);
    QTRY_VERIFY(!coloured(ui));
    const QQuickItem* page = part(ui, 0, "filePage");
    QCOMPARE(page->property("status").toInt(), kReady);
    ui.shot(QStringLiteral("monochrome"));
    prefs.setTheme(owl::core::Preferences::Dark);
    QTRY_VERIFY(coloured(ui));
  }

 private:
  /** Whether anything of the first icon but the ground has a colour. */
  static bool coloured(UiHarness& ui) {
    const QQuickItem* icon = ui.find(QStringLiteral("icon0"));
    const QImage image = ui.view().grabWindow();
    const qreal ratio = image.devicePixelRatio();
    // Down the page's left side, and across the label.
    for (qreal y = 20; y < 70; ++y) {
      const QPointF point = icon->mapToScene(QPointF(13.5, y)) * ratio;
      const QColor color = image.pixelColor(point.toPoint());
      if (color.blue() > color.green() + 24) return true;
    }
    return false;
  }

  static QQuickItem* part(const UiHarness& ui, int icon, const char* name) {
    return UiHarness::inside(ui.find(QStringLiteral("icon%1").arg(icon)),
                             QString::fromLatin1(name));
  }
};

QTEST_MAIN(TestUiFileIcons)
#include "tst_ui_fileicons.moc"

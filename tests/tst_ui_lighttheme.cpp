// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QMetaObject>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "colors.h"
#include "fileactions_stub.h"
#include "preferences.h"
#include "resourceaddresses.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// What lies on the theme's ground (a Home tile's name under its picture, a
// list's current line, the search box) beside what lies on a surface dark
// in both themes (a drawer tile's bar, over its picture).
const QByteArray kScene =
    "import QtQuick\n"
    "import Ui\n"
    "Column {\n"
    "    width: 360\n"
    "    spacing: 8\n"
    "    HomeTile {\n"
    "        width: 170\n"
    "        height: 200\n"
    "        item: ({ name: \"clip.mp4\", subtitle: \"3 min\",\n"
    "                 source: \"file:///m/clip.mp4\" })\n"
    "    }\n"
    "    MediaTile {\n"
    "        objectName: \"mediaTile\"\n"
    "        width: 170\n"
    "        height: 140\n"
    "        label: \"clip.mp4\"\n"
    "    }\n"
    "    MediaLine {\n"
    "        width: 360\n"
    "        label: \"clip.mp4\"\n"
    "        current: true\n"
    "    }\n"
    "    SearchBox {\n"
    "        objectName: \"search\"\n"
    "        width: 300\n"
    "        text: \"abc\"\n"
    "    }\n"
    "}\n";

// The icons: a drawer header's, a Home button's, and the player's corner.
const QByteArray kIcons =
    "import QtQuick\n"
    "import Ui\n"
    "Column {\n"
    "    width: 360\n"
    "    HeaderButton {\n"
    "        objectName: \"header\"\n"
    "        source: \"../icons/arrow-left.svg\"\n"
    "    }\n"
    "    CircleButton {\n"
    "        objectName: \"circle\"\n"
    "        source: \"../icons/search.svg\"\n"
    "    }\n"
    "    TopCorner {}\n"
    "    CircleButton {\n"
    "        objectName: \"eye\"\n"
    "        source: \"../icons/eye.svg\"\n"
    "    }\n"
    "    FeedNav {}\n"
    "}\n";

QColor tintOf(const QQuickItem* item) {
  return item ? item->property("tint").value<QColor>() : QColor();
}

/** The address of the picture item shows, once loaded: its first Image's. */
QString drawnOf(const QQuickItem* item) {
  if (item == nullptr) return {};
  if (item->inherits("QQuickImage")) {
    constexpr int kReady = 1;  // Image.Ready
    return item->property("status").toInt() == kReady
               ? item->property("source").toUrl().toString()
               : QString();
  }
  for (const QQuickItem* child : item->childItems()) {
    if (const QString drawn = drawnOf(child); !drawn.isEmpty()) return drawn;
  }
  return {};
}

QColor colorOf(const QQuickItem* item) {
  return item ? item->property("color").value<QColor>() : QColor();
}

}  // namespace

// The light theme (the user's requests of 2026-11-23: "cria um modo claro",
// "se atente a isso", the hardcoded colours that broke it): white only
// where what is under it is dark in both themes.
class TestUiLightTheme : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // On the ground the theme's ink (navy in light); on a drawer tile's bar,
  // over its picture, the dark half's dim grey, as in dark.
  void onTheGroundTheInkOverPicturesTheLight() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    prefs.setTheme(owl::core::Preferences::Light);
    const QColor ink = owl::presentation::style::Colors::of(
        owl::presentation::style::Colors::SecondaryColor);
    QCOMPARE(ink, owl::presentation::style::Colors::of(
                      owl::presentation::style::Colors::Navy));
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("homeTileName"))), ink);
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("lineLabel"))), ink);
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("tileLabel"))),
                 owl::presentation::style::Colors::pair(
                     owl::presentation::style::Colors::DimTextColor)
                     .dark);

    // The search box's ✕, and its line under focus.
    QQuickItem* clear = ui.find(QStringLiteral("searchClear"));
    QVERIFY(clear && clear->isVisible());
    QTRY_COMPARE(colorOf(clear->property("contentItem").value<QQuickItem*>()),
                 ink);
    ui.find(QStringLiteral("search"))->forceActiveFocus();
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("searchLine"))), ink);
    ui.shot(QStringLiteral("light"));

    // The current drawer tile's name stays white on its dark bar.
    ui.find(QStringLiteral("mediaTile"))->setProperty("current", true);
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("tileLabel"))),
                 QColor(Qt::white));
  }

  // A held item's menu is clear glass in light: its words the ink.
  void theItemMenuReadsInLight() {
    owl::core::Preferences prefs(nullptr);
    owl::storage::FileActions actions;
    UiHarness ui;
    QQuickItem* menu = ui.load(
        QStringLiteral("Ui"), QStringLiteral("ItemActions"),
        {{QStringLiteral("fileActions"), QVariant::fromValue(&actions)}});
    QVERIFY(menu);
    prefs.setTheme(owl::core::Preferences::Light);
    QVERIFY(QMetaObject::invokeMethod(
        menu, "openFor", Q_ARG(QUrl, QUrl(QStringLiteral("file:///m/a.mp4"))),
        Q_ARG(QString, QStringLiteral("a.mp4")), Q_ARG(int, -1),
        Q_ARG(QQuickItem*, menu), Q_ARG(double, 10.0), Q_ARG(double, 10.0)));
    QTRY_VERIFY(ui.find(QStringLiteral("menuLabel")) &&
                ui.find(QStringLiteral("menuLabel"))->isVisible());
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("menuLabel"))),
                 owl::presentation::style::Colors::of(
                     owl::presentation::style::Colors::Navy));
    ui.shot(QStringLiteral("menu"));
  }

  // The white SVGs (icons/*.svg) on the ground are the ink in light,
  // #09102b, as the paired icons' light variants are (the user's request
  // of 2026-11-24: "deixa os svgs pretos no tema claro"); their own white,
  // untinted, in dark. Over the player they stay white in both.
  void theIconsAreTheInkInLight() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.loadInline(kIcons, {}));
    QQuickItem* header = ui.find(QStringLiteral("header"));
    QQuickItem* circle = ui.find(QStringLiteral("circle"));
    QQuickItem* corner = ui.find(QStringLiteral("cornerSettings"));
    // The eye and the one-column feed's buttons (2026-12-15, the user:
    // "Não esquece de inverter a cor no tema claro").
    QQuickItem* eye = ui.find(QStringLiteral("eye"));
    QQuickItem* nav = ui.find(QStringLiteral("navNext"));
    QVERIFY(header && circle && corner && eye && nav);
    QCOMPARE(tintOf(header).alpha(), 0);
    QCOMPARE(tintOf(circle).alpha(), 0);
    QCOMPARE(tintOf(eye).alpha(), 0);
    QCOMPARE(tintOf(nav).alpha(), 0);
    prefs.setTheme(owl::core::Preferences::Light);
    const QColor ink = owl::presentation::style::Colors::of(
        owl::presentation::style::Colors::Navy);
    QCOMPARE(ink, QColor(0x09, 0x10, 0x2b));
    QTRY_COMPARE(tintOf(header), ink);
    QTRY_COMPARE(tintOf(circle), ink);
    QTRY_COMPARE(tintOf(eye), ink);
    QTRY_COMPARE(tintOf(nav), ink);
    // And drawn in it, not only asked for (0.1.113 left the icons whose
    // address was written "../icons/x.svg" white on the light ground).
    const QString inked = QStringLiteral(OWL_ICON_URL "ff09102b/");
    for (const QQuickItem* item : {header, circle, eye, nav}) {
      QTRY_VERIFY2(drawnOf(item).startsWith(inked), qPrintable(drawnOf(item)));
    }
    QCOMPARE(tintOf(corner).alpha(), 0);
    ui.shot(QStringLiteral("icons"));
  }

  // Back in dark, the same items are white again.
  void darkIsWhite() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    prefs.setTheme(owl::core::Preferences::Light);
    prefs.setTheme(owl::core::Preferences::Dark);
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("homeTileName"))),
                 QColor(Qt::white));
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("lineLabel"))),
                 QColor(Qt::white));
  }
};

QTEST_MAIN(TestUiLightTheme)
#include "tst_ui_lighttheme.moc"

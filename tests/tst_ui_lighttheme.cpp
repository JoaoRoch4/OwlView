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
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// What lies on the theme's ground (a Home tile's name under its picture, a
// list's current line, the search box) beside what lies on a surface dark
// in both themes (a drawer tile's bar, over its picture).
const QByteArray kScene =
    "import QtQuick\n"
    "import MediaPlayer\n"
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
    Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    prefs.setTheme(Preferences::Light);
    const QColor ink = Colors::of(Colors::SecondaryColor);
    QCOMPARE(ink, Colors::of(Colors::Navy));
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("homeTileName"))), ink);
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("lineLabel"))), ink);
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("tileLabel"))),
                 Colors::pair(Colors::DimTextColor).dark);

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
    Preferences prefs(nullptr);
    FileActions actions;
    UiHarness ui;
    QQuickItem* menu = ui.load(
        QStringLiteral("MediaPlayer"), QStringLiteral("ItemActions"),
        {{QStringLiteral("fileActions"), QVariant::fromValue(&actions)}});
    QVERIFY(menu);
    prefs.setTheme(Preferences::Light);
    QVERIFY(QMetaObject::invokeMethod(
        menu, "openFor", Q_ARG(QUrl, QUrl(QStringLiteral("file:///m/a.mp4"))),
        Q_ARG(QString, QStringLiteral("a.mp4")), Q_ARG(int, -1),
        Q_ARG(QQuickItem*, menu), Q_ARG(double, 10.0), Q_ARG(double, 10.0)));
    QTRY_VERIFY(ui.find(QStringLiteral("menuLabel")) &&
                ui.find(QStringLiteral("menuLabel"))->isVisible());
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("menuLabel"))),
                 Colors::of(Colors::Navy));
    ui.shot(QStringLiteral("menu"));
  }

  // Back in dark, the same items are white again.
  void darkIsWhite() {
    Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.loadInline(kScene, {}));
    prefs.setTheme(Preferences::Light);
    prefs.setTheme(Preferences::Dark);
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("homeTileName"))),
                 QColor(Qt::white));
    QTRY_COMPARE(colorOf(ui.find(QStringLiteral("lineLabel"))),
                 QColor(Qt::white));
  }
};

QTEST_MAIN(TestUiLightTheme)
#include "tst_ui_lighttheme.moc"

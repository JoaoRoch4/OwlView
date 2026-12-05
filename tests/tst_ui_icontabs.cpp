// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "colors.h"
#include "preferences.h"
#include "tabs.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The file browser's header as FileBrowserPanel lays it out: ← and its
// tabs, as icons, in one row.
const QByteArray kScene =
    "import QtQuick\n"
    "import QtQuick.Layouts\n"
    "import MediaPlayer\n"
    "import io.qt.filenameprovider\n"
    "RowLayout {\n"
    "    id: header\n"
    "    readonly property FileTabs tabs: FileTabs {}\n"
    "    height: 36\n"
    "    spacing: 0\n"
    "    HeaderButton {\n"
    "        source: \"icons/arrow-left.svg\"\n"
    "    }\n"
    "    IconTabs {\n"
    "        tabs: header.tabs\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton (the theme).
  UiHarness ui;
  QQuickItem* header = nullptr;

  bool open() {
    header = ui.loadInline(kScene, {});
    return header != nullptr;
  }
  owl::presentation::ui::FileTabs* tabs() const {
    return header->property("tabs").value<owl::presentation::ui::FileTabs*>();
  }
  QQuickItem* tab(const char* key) const {
    return ui.find(QStringLiteral("tab-") + QLatin1String(key));
  }
  QQuickItem* count(const char* key) const {
    QQuickItem* item = tab(key);
    return item ? UiHarness::inside(item, QStringLiteral("tabCount")) : nullptr;
  }
};

QColor tintOf(const QQuickItem* item) {
  return item ? item->property("tint").value<QColor>() : QColor();
}

}  // namespace

// The file browser's tabs, as icons, read from Tabs (the user's requests of
// 2026-11-23/24: "cria a classe mãe tabs para todas as abas", "siga a
// hierarquia"), as the finger uses them.
class TestUiIconTabs : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // The files open at first; a tap on the downloads opens them, lit and in
  // the ink, the others dim.
  void aTapOpensItsTab() {
    Scene scene;
    QVERIFY(scene.open());
    QCOMPARE(scene.tabs()->current(), QStringLiteral("files"));
    QVERIFY(scene.tab("files")->property("active").toBool());
    scene.ui.tap(scene.tab("downloads"));
    QTRY_COMPARE(scene.tabs()->current(), QStringLiteral("downloads"));
    QVERIFY(scene.tab("downloads")->property("active").toBool());
    QVERIFY(!scene.tab("files")->property("active").toBool());
    QCOMPARE(tintOf(scene.tab("downloads")),
             owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::SecondaryColor));
    QCOMPARE(tintOf(scene.tab("files")),
             owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::SecondaryTextColor));
    scene.ui.shot(QStringLiteral("downloads"));
  }

  // A tap on the tab already open says so (its list back to the top).
  void theOpenTabTappedIsReselected() {
    Scene scene;
    QVERIFY(scene.open());
    QSignalSpy reselected(scene.tabs(),
                          &owl::presentation::ui::Tabs::reselected);
    scene.ui.tap(scene.tab("files"));
    QTRY_COMPARE(reselected.count(), 1);
    QCOMPARE(reselected.at(0).at(0).toString(), QStringLiteral("files"));
  }

  // What is under way counts on its tab, in the violet badge; none, no
  // badge.
  void theCountsShowOnTheirTabs() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(!scene.count("downloads")->isVisible());
    scene.tabs()->setDownloadCount(2);
    QTRY_VERIFY(scene.count("downloads") &&
                scene.count("downloads")->isVisible());
    QCOMPARE(scene.count("downloads")->property("color").value<QColor>(),
             owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::BadgeColor));
    QVERIFY(!scene.count("files")->isVisible());
    scene.ui.shot(QStringLiteral("count"));
    scene.tabs()->setDownloadCount(0);
    QTRY_VERIFY(!scene.count("downloads")->isVisible());
  }

  // Without MediaCodec, no conversions tab.
  void noConversionsNoTab() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.tab("conversions"));
    scene.tabs()->setConversions(false);
    QTRY_VERIFY(!scene.tab("conversions"));
  }

  // In light, the open tab is the ink, navy.
  void lightIsTheInk() {
    Scene scene;
    QVERIFY(scene.open());
    scene.prefs.setTheme(owl::core::Preferences::Light);
    QTRY_COMPARE(tintOf(scene.tab("files")),
                 owl::presentation::style::Colors::of(
                     owl::presentation::style::Colors::Navy));
  }
};

QTEST_MAIN(TestUiIconTabs)
#include "tst_ui_icontabs.moc"

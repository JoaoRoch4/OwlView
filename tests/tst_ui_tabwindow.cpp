// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QPointF>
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
#include "tagscan.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The settings' tabs over two pages as SettingsPanel holds them: Playback,
// long enough to scroll, and Appearance.
const QByteArray kScene =
    "import QtQuick\n"
    "import MediaPlayer\n"
    "import io.qt.filenameprovider\n"
    "TabWindow {\n"
    "    id: window\n"
    "    height: 802\n"
    "    title: \"Settings\"\n"
    "    tabs: SettingsTabs {}\n"
    "    Column {\n"
    "        objectName: \"page-playback\"\n"
    "        width: parent.width\n"
    "        visible: window.tabs.current === \"playback\"\n"
    "        Repeater {\n"
    "            model: 40\n"
    "            delegate: Rectangle {\n"
    "                width: 300\n"
    "                height: 48\n"
    "                color: \"transparent\"\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    Rectangle {\n"
    "        objectName: \"page-appearance\"\n"
    "        width: parent.width\n"
    "        height: 120\n"
    "        visible: window.tabs.current === \"appearance\"\n"
    "    }\n"
    "}\n";

struct Scene {
  owl::core::Preferences prefs{
      nullptr};  // The app's singleton (the glass, the theme).
  // The settings' Image Board Helper page reads it (the tags of the
  // files kept).
  owl::jobs::TagScan scan{nullptr};
  UiHarness ui;
  QQuickItem* window = nullptr;

  bool open() {
    window = ui.loadInline(kScene, {});
    return window != nullptr;
  }
  owl::presentation::ui::Tabs* tabs() const {
    return window->property("tabs").value<owl::presentation::ui::Tabs*>();
  }
  QQuickItem* tab(const char* key) const {
    return ui.find(QStringLiteral("tab-") + QLatin1String(key));
  }
  QQuickItem* page(const char* key) const {
    return ui.find(QStringLiteral("page-") + QLatin1String(key));
  }
  qreal pageY() const { return window->property("pageY").toReal(); }
  // The tab's middle within the window's width (a tab the list hasn't made
  // isn't).
  bool inSight(QQuickItem* tab) const {
    if (tab == nullptr) return false;
    const QPointF middle =
        tab->mapToScene(QPointF(tab->width() / 2, tab->height() / 2));
    return middle.x() > 0 && middle.x() < window->width();
  }
};

QColor titleColor(QQuickItem* tab) {
  auto* title = tab->property("contentItem").value<QQuickItem*>();
  return title ? title->property("color").value<QColor>() : QColor();
}

}  // namespace

// The settings' own window with tabs (the user's request of 2026-11-23:
// "faz a janela própria de configurações com abas e cria a classe mãe tabs
// para todas as abas"), as the finger uses it.
class TestUiTabWindow : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // The first tab open; a tap on another opens its page, the glow under
  // it and its title in the ink.
  void aTapOpensItsPage() {
    Scene scene;
    QVERIFY(scene.open());
    QCOMPARE(scene.tabs()->current(), QStringLiteral("playback"));
    QVERIFY(scene.page("playback")->isVisible());
    QVERIFY(!scene.page("appearance")->isVisible());
    QQuickItem* files = scene.tab("files");
    QVERIFY(files && scene.inSight(files));
    scene.ui.tap(files);
    QTRY_COMPARE(scene.tabs()->current(), QStringLiteral("files"));
    QVERIFY(!scene.page("playback")->isVisible());
    // The ink and the glow come over as TabAnim says (Animations).
    QTRY_COMPARE(titleColor(files),
                 owl::presentation::style::Colors::of(
                     owl::presentation::style::Colors::SecondaryColor));
    QTRY_COMPARE(titleColor(scene.tab("playback")),
                 owl::presentation::style::Colors::of(
                     owl::presentation::style::Colors::SecondaryTextColor));
    QTRY_VERIFY(
        UiHarness::inside(files, QStringLiteral("tabGlow"))->isVisible());
    QTRY_VERIFY(
        !UiHarness::inside(scene.tab("playback"), QStringLiteral("tabGlow"))
             ->isVisible());
    scene.ui.shot(QStringLiteral("files"));
  }

  // The open tab's glow fades in, never jumps (the user's request of
  // 2026-11-24, TabAnim): right after the tap it is on its way, and it
  // arrives whole; the old tab's goes the same way.
  void theGlowComesOverTheOpenTab() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* files = scene.tab("files");
    QVERIFY(files && scene.inSight(files));
    QQuickItem* glow = UiHarness::inside(files, QStringLiteral("tabGlow"));
    QQuickItem* old =
        UiHarness::inside(scene.tab("playback"), QStringLiteral("tabGlow"));
    QVERIFY(glow && old);
    QCOMPARE(glow->opacity(), 0.0);
    QCOMPARE(old->opacity(), 1.0);
    scene.ui.tap(files);
    QCOMPARE(scene.tabs()->current(), QStringLiteral("files"));
    QVERIFY2(glow->opacity() < 1.0, "the glow jumped in");
    QVERIFY2(old->opacity() > 0.0, "the old glow jumped out");
    QTRY_COMPARE(glow->opacity(), 1.0);
    QTRY_COMPARE(old->opacity(), 0.0);
    QVERIFY(!old->isVisible());
  }

  // Eight tabs don't fit the phone's width: the bar slides under the
  // finger to the last ones, and a tab opened from elsewhere (Back) comes
  // into sight.
  void theBarSlidesToTheOthers() {
    Scene scene;
    QVERIFY(scene.open());
    // Out of sight at first: the list hasn't even made it.
    QQuickItem* appearance = scene.tab("appearance");
    QVERIFY(!appearance || !scene.inSight(appearance));
    scene.ui.drag(scene.ui.find(QStringLiteral("windowTabs")),
                  QPointF(-500, 0));
    QTRY_VERIFY((appearance = scene.tab("appearance")) &&
                scene.inSight(appearance));
    // At rest: a tap on a sliding bar only stops it, as on the phone.
    QTRY_VERIFY(
        !scene.ui.find(QStringLiteral("tabList"))->property("moving").toBool());
    scene.ui.tap(appearance);
    QTRY_COMPARE(scene.tabs()->current(), QStringLiteral("appearance"));
    QTRY_VERIFY(scene.page("appearance")->isVisible());
    scene.tabs()->setCurrent(QStringLiteral("playback"));
    QTRY_VERIFY(scene.inSight(scene.tab("playback")));
    scene.tabs()->setCurrent(QStringLiteral("permissions"));
    QTRY_VERIFY(scene.inSight(scene.tab("permissions")));
  }

  // Scrolled down a page, a tap on its own tab brings it back to the top.
  void theOpenTabTappedGoesToTheTop() {
    Scene scene;
    QVERIFY(scene.open());
    const qreal top = scene.pageY();
    scene.ui.drag(scene.ui.find(QStringLiteral("windowPage")),
                  QPointF(0, -400));
    QTRY_VERIFY(scene.pageY() > top + 100);
    scene.ui.tap(scene.tab("playback"));
    QTRY_COMPARE(scene.pageY(), top);
    QCOMPARE(scene.tabs()->current(), QStringLiteral("playback"));
  }

  // ← is Back's way out.
  void theArrowGoesBack() {
    Scene scene;
    QVERIFY(scene.open());
    QSignalSpy back(scene.window, SIGNAL(backTapped()));
    scene.ui.tap(scene.ui.find(QStringLiteral("windowBack")));
    QTRY_COMPARE(back.count(), 1);
  }

  // In light, the open tab's title is navy, not white.
  void lightReadsInTheInk() {
    Scene scene;
    QVERIFY(scene.open());
    scene.prefs.setTheme(owl::core::Preferences::Light);
    QTRY_COMPARE(titleColor(scene.tab("playback")),
                 owl::presentation::style::Colors::of(
                     owl::presentation::style::Colors::Navy));
    scene.ui.shot(QStringLiteral("light"));
  }
};

QTEST_MAIN(TestUiTabWindow)
#include "tst_ui_tabwindow.moc"

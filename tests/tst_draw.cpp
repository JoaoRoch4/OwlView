// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include "draw.h"
#include "drawwindows.h"
#include "preferences.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

// What the app draws, as one tree of classes down to Draw (the user's
// request of 2026-11-23): every window a kind of DrawWindows, each with its
// shape, tone, shadow and light, and the glass's one set of parameters.
class TestDraw : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Every kind is a DrawWindows, and a Draw.
  void theKindsAreWindowsAndDraws() {
    Preferences prefs(nullptr);
    DrawDialog dialog;
    DrawMenu menu;
    DrawPanel panel;
    DrawBar bar;
    for (QObject* kind :
         {static_cast<QObject*>(&dialog), static_cast<QObject*>(&menu),
          static_cast<QObject*>(&panel), static_cast<QObject*>(&bar)}) {
      QVERIFY(qobject_cast<DrawWindows*>(kind) != nullptr);
      QVERIFY(qobject_cast<Draw*>(kind) != nullptr);
      QVERIFY(kind->inherits("Draw"));
    }
  }

  // Each kind's own shape and shadow: a dialog the roundest and deepest, a
  // menu close, a panel and a bar square; a panel's shadow toward the
  // player, a bar's none of its own (BarShadow).
  void eachKindHasItsShape() {
    Preferences prefs(nullptr);
    const DrawDialog dialog;
    const DrawMenu menu;
    const DrawPanel panel;
    const DrawBar bar;
    QCOMPARE(dialog.radius(), 16.0);
    QCOMPARE(menu.radius(), 4.0);
    QCOMPARE(panel.radius(), 0.0);
    QCOMPARE(bar.radius(), 0.0);
    QVERIFY(dialog.shadowBlur() > menu.shadowBlur());
    QVERIFY(menu.shadowBlur() > 0);
    QCOMPARE(bar.shadowBlur(), 0.0);
    // Lit from the top: the dialog and the panel.
    QVERIFY(dialog.lightReach() > 0);
    QVERIFY(panel.lightReach() > 0);
    QCOMPARE(menu.lightReach(), 0.0);
    // The menu stands out lighter than what it opens over.
    QVERIFY(menu.tone().lightness() > panel.tone().lightness());
  }

  // A drawer's shadow falls toward the player: to the left of one from the
  // right, to the right of one from the left; none in landscape, where it
  // fills the screen. Its content's margins widen there.
  void aDrawersShadowFallsTowardThePlayer() {
    Preferences prefs(nullptr);
    DrawPanel panel;
    QVERIFY(panel.shadowBlur() > 0);
    QVERIFY(panel.shadowOffset().x() < 0);
    QSignalSpy changed(&panel, &Draw::styleChanged);
    panel.setFromLeft(true);
    QCOMPARE(changed.count(), 1);
    QVERIFY(panel.shadowOffset().x() > 0);
    const qreal portrait = panel.sideMargin();
    panel.setLandscape(true);
    QCOMPARE(panel.shadowBlur(), 0.0);
    QVERIFY(panel.sideMargin() > portrait);
  }

  // One glass for all: every kind's surface lets through what the slider
  // says, and the same blur.
  void theGlassIsTheSameForAll() {
    Preferences prefs(nullptr);
    prefs.setGlassTransparency(0.35);
    const DrawDialog dialog;
    const DrawMenu menu;
    const DrawPanel panel;
    const DrawBar bar;
    for (const DrawWindows* kind : {static_cast<const DrawWindows*>(&dialog),
                                    static_cast<const DrawWindows*>(&menu),
                                    static_cast<const DrawWindows*>(&panel),
                                    static_cast<const DrawWindows*>(&bar)}) {
      QVERIFY(kind->glass());
      QVERIFY(kind->blurs());
      // The glass's own 0.85 times the 0.65 the slider leaves.
      QCOMPARE(qRound(kind->tint().alphaF() * 100), 55);
      QCOMPARE(kind->reach(), dialog.reach());
      QCOMPARE(kind->saturation(), dialog.saturation());
    }
  }

  // The slider moved: every window hears it, and its tint follows.
  void theSliderReachesEveryWindow() {
    Preferences prefs(nullptr);
    DrawMenu menu;
    DrawPanel panel;
    QSignalSpy menuSpy(&menu, &Draw::styleChanged);
    QSignalSpy panelSpy(&panel, &Draw::styleChanged);
    prefs.setGlassTransparency(0.6);
    QCOMPARE(menuSpy.count(), 1);
    QCOMPARE(panelSpy.count(), 1);
    QCOMPARE(qRound(menu.tint().alphaF() * 100), 34);
    QCOMPARE(qRound(panel.tint().alphaF() * 100), 34);
  }

  // The glass off: no blur, and each window's own opaque surface (a
  // portrait drawer's all but opaque, a landscape one's opaque).
  void noGlassIsOpaque() {
    Preferences prefs(nullptr);
    prefs.setGlass(false);
    DrawPanel panel;
    const DrawMenu menu;
    QVERIFY(!panel.blurs());
    QCOMPARE(menu.tint(), menu.opaqueTone());
    QCOMPARE(menu.tint().alphaF(), 1.0F);
    QCOMPARE(qRound(panel.tint().alphaF() * 100), 97);
    QSignalSpy changed(&panel, &Draw::styleChanged);
    panel.setLandscape(true);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(panel.tint().alphaF(), 1.0F);
    // The blur alone off: still glass, no blur.
    prefs.setGlass(true);
    prefs.setGlassBlur(false);
    QVERIFY(panel.glass());
    QVERIFY(!panel.blurs());
  }
  // The light theme (Colors): every window's tone and shadow follow it,
  // and every one hears the switch.
  void theThemeReachesEveryWindow() {
    Preferences prefs(nullptr);
    DrawPanel panel;
    DrawMenu menu;
    const QColor dark_panel = panel.tone();
    QSignalSpy changed(&panel, &Draw::styleChanged);
    prefs.setTheme(Preferences::Light);
    QCOMPARE(changed.count(), 1);
    QVERIFY(panel.tone().lightness() > dark_panel.lightness());
    // Clear glass, not white.
    QCOMPARE(menu.tone().rgb(), QColor(Qt::white).rgb());
    QVERIFY(menu.tone().alphaF() < 1);
    // Shadows in navy, not black, and lighter.
    QVERIFY(menu.shadowColor().blue() > menu.shadowColor().red());
    QVERIFY(menu.shadowColor().alphaF() < 0.3F);
    // The glass's tint is the light tone, as translucent as before.
    QCOMPARE(panel.tint().rgb(), QColor(Qt::white).rgb());
  }
};

QTEST_MAIN(TestDraw)
#include "tst_draw.moc"

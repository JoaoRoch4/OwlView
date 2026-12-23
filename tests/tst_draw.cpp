// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QList>
#include <QMetaObject>
#include <QMetaProperty>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "draw.h"
#include "drawwindows.h"
#include "lamp.h"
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
    owl::core::Preferences prefs(nullptr);
    owl::presentation::style::DrawDialog dialog;
    owl::presentation::style::DrawMenu menu;
    owl::presentation::style::DrawPanel panel;
    owl::presentation::style::DrawBar bar;
    for (QObject* kind :
         {static_cast<QObject*>(&dialog), static_cast<QObject*>(&menu),
          static_cast<QObject*>(&panel), static_cast<QObject*>(&bar)}) {
      QVERIFY(qobject_cast<owl::presentation::style::DrawWindows*>(kind) !=
              nullptr);
      QVERIFY(qobject_cast<owl::presentation::style::Draw*>(kind) != nullptr);
      QVERIFY(kind->inherits("owl::presentation::style::Draw"));
    }
  }

  // Each kind's own shape and shadow: a dialog the roundest and deepest, a
  // menu close, a panel and a bar square; a panel's shadow toward the
  // player, a bar's none of its own (BarShadow).
  void eachKindHasItsShape() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::DrawDialog dialog;
    const owl::presentation::style::DrawMenu menu;
    const owl::presentation::style::DrawPanel panel;
    const owl::presentation::style::DrawBar bar;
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

  // Modals.open: true from the first modal open to the last closed, a menu
  // over a dialog included; one destroyed while open lets go.
  void theModalsCountWhoIsOpen() {
    owl::core::Preferences prefs(nullptr);
    const auto* const modals = owl::presentation::style::Modals::instance();
    QSignalSpy changed(modals, &owl::presentation::style::Modals::openChanged);
    owl::presentation::style::DrawDialog dialog;
    QVERIFY(!modals->open());
    dialog.setOpen(true);
    dialog.setOpen(true);
    QVERIFY(modals->open());
    {
      owl::presentation::style::DrawMenu menu;
      menu.setOpen(true);
      dialog.setOpen(false);
      QVERIFY(modals->open());
    }
    QVERIFY(!modals->open());
    QCOMPARE(changed.count(), 2);
  }

  // The context menus (2026-11-28): one parent under DrawWindows, a menu's
  // glass (DrawMenu's, the sort and view menus') and README §11's rows;
  // modal, a shadow that shows; the video's a little wider than an item's.
  void theContextMenusShareAParent() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::DrawMenu menu;
    const owl::presentation::style::DrawItemMenu item;
    const owl::presentation::style::DrawVideoMenu video;
    for (const owl::presentation::style::DrawContextMenu* kind :
         {static_cast<const owl::presentation::style::DrawContextMenu*>(&item),
          static_cast<const owl::presentation::style::DrawContextMenu*>(
              &video)}) {
      QVERIFY(qobject_cast<const owl::presentation::style::DrawWindows*>(
                  kind) != nullptr);
      QVERIFY(kind->inherits("owl::presentation::style::DrawContextMenu"));
      QVERIFY(!kind->inherits("owl::presentation::style::DrawMenu"));
      QCOMPARE(kind->radius(), menu.radius());
      QCOMPARE(kind->tone(), menu.tone());
      // Modal, with a shadow denser than a menu's, grown past it and
      // falling further (AutorTodo: "com sombra e modal").
      QVERIFY(kind->modal());
      QVERIFY(kind->shadowBlur() > 0);
      QVERIFY(kind->shadowColor().alphaF() > menu.shadowColor().alphaF());
      QVERIFY(kind->shadowSpread() > menu.shadowSpread());
      QVERIFY(kind->shadowOffset().y() > menu.shadowOffset().y());
      QCOMPARE(kind->rowHeight(), 48.0);
      QCOMPARE(kind->iconColumn(), 56.0);
      QCOMPARE(kind->margins(), 8.0);
    }
    // Every dialog and menu is a DrawModal (the user, 2026-12-22: "a base
    // para todos os modais do programa"), a panel isn't.
    QVERIFY(menu.modal());
    QVERIFY(menu.inherits("owl::presentation::style::DrawModal"));
    QVERIFY(owl::presentation::style::DrawTagWindow().modal());
    QVERIFY(!owl::presentation::style::DrawPanel().modal());
    QCOMPARE(item.menuWidth(), 280.0);
    QVERIFY(video.menuWidth() > item.menuWidth());
    // QML reads them as properties.
    QCOMPARE(video.property("rowHeight").toReal(), 48.0);
    QCOMPARE(item.property("menuWidth").toReal(), 280.0);
  }

  // A drawer's shadow falls away from the lamp, as every shadow (Lamp,
  // 2026-11-28: down and to the left, whatever side it comes from); none
  // in landscape, where it fills the screen. Its content's margins widen
  // there.
  void aDrawersShadowFallsAwayFromTheLamp() {
    owl::core::Preferences prefs(nullptr);
    owl::presentation::style::DrawPanel panel;
    QVERIFY(panel.shadowBlur() > 0);
    QVERIFY(panel.shadowOffset().x() < 0);
    QVERIFY(panel.shadowOffset().y() > 0);
    QCOMPARE(panel.shadowOffset(),
             owl::presentation::style::Shadow::offsetFor(10));
    QSignalSpy changed(&panel, &owl::presentation::style::Draw::styleChanged);
    const qreal portrait = panel.sideMargin();
    panel.setLandscape(true);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(panel.shadowBlur(), 0.0);
    QVERIFY(panel.sideMargin() > portrait);
  }

  // Every window's shadow falls away from the lamp (down and to the left).
  void everyShadowFallsAwayFromTheLamp() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::DrawDialog dialog;
    const owl::presentation::style::DrawMenu menu;
    const owl::presentation::style::DrawItemMenu item;
    const owl::presentation::style::DrawPanel panel;
    for (const owl::presentation::style::Draw* kind :
         {static_cast<const owl::presentation::style::Draw*>(&dialog),
          static_cast<const owl::presentation::style::Draw*>(&menu),
          static_cast<const owl::presentation::style::Draw*>(&item),
          static_cast<const owl::presentation::style::Draw*>(&panel)}) {
      QVERIFY(kind->shadowOffset().x() < 0);
      QVERIFY(kind->shadowOffset().y() > 0);
      QCOMPARE(-kind->shadowOffset().x(), kind->shadowOffset().y());
    }
  }

  // One glass for all: every kind's surface lets through what the slider
  // says, and the same blur.
  void theGlassIsTheSameForAll() {
    owl::core::Preferences prefs(nullptr);
    prefs.setGlassTransparency(0.35);
    const owl::presentation::style::DrawDialog dialog;
    const owl::presentation::style::DrawMenu menu;
    const owl::presentation::style::DrawPanel panel;
    const owl::presentation::style::DrawBar bar;
    for (const owl::presentation::style::DrawWindows* kind :
         {static_cast<const owl::presentation::style::DrawWindows*>(&dialog),
          static_cast<const owl::presentation::style::DrawWindows*>(&menu),
          static_cast<const owl::presentation::style::DrawWindows*>(&panel),
          static_cast<const owl::presentation::style::DrawWindows*>(&bar)}) {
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
    owl::core::Preferences prefs(nullptr);
    owl::presentation::style::DrawMenu menu;
    owl::presentation::style::DrawPanel panel;
    QSignalSpy menuSpy(&menu, &owl::presentation::style::Draw::styleChanged);
    QSignalSpy panelSpy(&panel, &owl::presentation::style::Draw::styleChanged);
    prefs.setGlassTransparency(0.6);
    QCOMPARE(menuSpy.count(), 1);
    QCOMPARE(panelSpy.count(), 1);
    QCOMPARE(qRound(menu.tint().alphaF() * 100), 34);
    QCOMPARE(qRound(panel.tint().alphaF() * 100), 34);
  }

  // The glass off: no blur, and each window's own opaque surface (a
  // portrait drawer's all but opaque, a landscape one's opaque).
  void noGlassIsOpaque() {
    owl::core::Preferences prefs(nullptr);
    prefs.setGlass(false);
    owl::presentation::style::DrawPanel panel;
    const owl::presentation::style::DrawMenu menu;
    QVERIFY(!panel.blurs());
    QCOMPARE(menu.tint(), menu.opaqueTone());
    QCOMPARE(menu.tint().alphaF(), 1.0F);
    QCOMPARE(qRound(panel.tint().alphaF() * 100), 97);
    QSignalSpy changed(&panel, &owl::presentation::style::Draw::styleChanged);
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
    owl::core::Preferences prefs(nullptr);
    owl::presentation::style::DrawPanel panel;
    owl::presentation::style::DrawMenu menu;
    const QColor dark_panel = panel.tone();
    QSignalSpy changed(&panel, &owl::presentation::style::Draw::styleChanged);
    prefs.setTheme(owl::core::Preferences::Light);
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

  // Whatever differs between the themes says so when the theme changes: a
  // CONSTANT one stayed as QML first read it (the edges, the light, the
  // base and the depth did, until a theme switch with the app open).
  void whatTheThemeChangesNotifies() {
    owl::core::Preferences prefs(nullptr);
    owl::presentation::style::DrawDialog dialog;
    owl::presentation::style::DrawMenu menu;
    owl::presentation::style::DrawPanel panel;
    owl::presentation::style::DrawScreen screen;
    owl::presentation::style::DrawBar bar;
    const QList<owl::presentation::style::Draw*> kinds{&dialog, &menu, &panel,
                                                       &screen, &bar};
    for (owl::presentation::style::Draw* draw : kinds) {
      const QMetaObject* meta = draw->metaObject();
      prefs.setTheme(owl::core::Preferences::Dark);
      QVariantList dark;
      for (int i = 0; i < meta->propertyCount(); ++i) {
        dark.append(meta->property(i).read(draw));
      }
      for (const auto theme :
           {owl::core::Preferences::Light, owl::core::Preferences::ViceCity,
            owl::core::Preferences::Monochrome}) {
        prefs.setTheme(theme);
        for (int i = 0; i < meta->propertyCount(); ++i) {
          const QMetaProperty property = meta->property(i);
          if (property.read(draw) == dark.at(i)) continue;
          QVERIFY2(property.hasNotifySignal(),
                   qPrintable(QStringLiteral("%1::%2").arg(
                       QString::fromLatin1(meta->className()),
                       QString::fromLatin1(property.name()))));
        }
      }
    }
  }

  // The settings' window fills the screen: square, no shadow, the panels'
  // light and their glow along its top; opaque with the glass off.
  void theScreenIsAPanelFillingIt() {
    owl::core::Preferences prefs(nullptr);
    owl::presentation::style::DrawScreen screen;
    owl::presentation::style::DrawPanel panel;
    QCOMPARE(screen.radius(), 0);
    QCOMPARE(screen.shadowBlur(), 0);
    QCOMPARE(screen.tone(), panel.tone());
    QCOMPARE(screen.lightColor(), panel.lightColor());
    QCOMPARE(screen.glowWidth(), panel.glowWidth());
    QVERIFY(screen.glowWidth() > 0);
    QCOMPARE(owl::presentation::style::DrawMenu().glowWidth(), 0);
    prefs.setGlass(false);
    QCOMPARE(screen.tint().alphaF(), 1);
  }
};

QTEST_MAIN(TestDraw)
#include "tst_draw.moc"

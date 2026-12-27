// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QPointF>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "colors.h"
#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

// Settings → Appearance (the user's request, 2026-11-20): the Vulkanic
// Ashes glass and its blur as two switches, the blur's only while the
// glass is on; and how much shows through it, a slider (2026-11-23).
class TestUiAppearance : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  void theSwitchesFlipThePreferences() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* glass = ui.find(QStringLiteral("glassToggle"));
    QQuickItem* blur = ui.find(QStringLiteral("blurToggle"));
    QVERIFY(glass);
    QVERIFY(blur);
    QVERIFY(glass->property("on").toBool());
    QVERIFY(blur->property("on").toBool());
    ui.tap(blur);
    QTRY_VERIFY(!prefs.glassBlur());
    QVERIFY(prefs.glass());
    ui.tap(blur);
    QTRY_VERIFY(prefs.glassBlur());
    ui.shot(QStringLiteral("both-on"));
  }

  // The lamp's light on the glass, a switch of its own (the user,
  // 2026-12-20: "Cria um toggle para desligar esse efeito de iluminação
  // também"): on by default, and out of reach with the glass off, keeping
  // its own value for when the glass comes back.
  void theLightSwitchFlipsTheLight() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* glass = ui.find(QStringLiteral("glassToggle"));
    QQuickItem* light = ui.find(QStringLiteral("lightToggle"));
    QVERIFY(glass);
    QVERIFY(light);
    QVERIFY(light->property("on").toBool());
    ui.tap(light);
    QTRY_VERIFY(!prefs.glassLight());
    QTRY_VERIFY(!light->property("on").toBool());
    QVERIFY(prefs.glass());
    QVERIFY(prefs.glassBlur());
    ui.tap(light);
    QTRY_VERIFY(prefs.glassLight());
    ui.tap(glass);
    QTRY_VERIFY(!prefs.glass());
    QTRY_VERIFY(!light->isEnabled());
    QVERIFY(!light->property("on").toBool());
    QVERIFY(prefs.glassLight());
    ui.shot(QStringLiteral("light-glass-off"));
  }

  // The navigation's sound (the user, 2026-12-23), on by default.
  void theSoundsSwitchFlipsTheSounds() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* sounds = ui.find(QStringLiteral("soundsToggle"));
    QVERIFY(sounds);
    QVERIFY(sounds->property("on").toBool());
    ui.tap(sounds);
    QTRY_VERIFY(!prefs.uiSounds());
    QTRY_VERIFY(!sounds->property("on").toBool());
    ui.tap(sounds);
    QTRY_VERIFY(prefs.uiSounds());
  }

  // `blur on` as a switch (the user, 2026-12-26: "Faz um togle logo no
  // menu"), off by default.
  void theBlurSwitchHidesThumbnailsAndNames() {
    owl::core::Preferences prefs(nullptr);
    prefs.setBlurThumbs(false);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* blur = ui.find(QStringLiteral("blurThumbsToggle"));
    QVERIFY(blur);
    // Its name since 2026-12-27 (the user: "renomeia o slider para modo
    // privacidade").
    QCOMPARE(blur->property("label").toString(),
             QStringLiteral("Privacy mode"));
    QVERIFY(!blur->property("on").toBool());
    ui.tap(blur);
    QTRY_VERIFY(prefs.blurThumbs());
    QTRY_VERIFY(blur->property("on").toBool());
    ui.shot(QStringLiteral("blur-on"));
    ui.tap(blur);
    QTRY_VERIFY(!prefs.blurThumbs());
  }

  // Full screen for the whole app (the user's request, 2026-11-25): on by
  // default, a switch here, not on the player.
  void theFullScreenSwitchIsTheWholeApps() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* full = ui.find(QStringLiteral("immersiveToggle"));
    QVERIFY(full);
    QVERIFY(full->property("on").toBool());
    ui.tap(full);
    QTRY_VERIFY(!prefs.immersive());
    QTRY_VERIFY(!full->property("on").toBool());
    ui.tap(full);
    QTRY_VERIFY(prefs.immersive());
  }

  // The glass off: the blur's switch is off and out of reach, and the blur
  // preference itself is kept for when the glass comes back.
  void noGlassNoBlur() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* glass = ui.find(QStringLiteral("glassToggle"));
    QQuickItem* blur = ui.find(QStringLiteral("blurToggle"));
    QVERIFY(glass);
    QVERIFY(blur);
    ui.tap(glass);
    QTRY_VERIFY(!prefs.glass());
    QTRY_VERIFY(!blur->isEnabled());
    QVERIFY(!blur->property("on").toBool());
    ui.tap(blur);
    QVERIFY(prefs.glassBlur());
    ui.shot(QStringLiteral("glass-off"));
    ui.tap(glass);
    QTRY_VERIFY(prefs.glass());
    QTRY_VERIFY(blur->isEnabled());
    QVERIFY(blur->property("on").toBool());
  }

  // The slider sets how much shows through every glass panel: dragged to
  // the right, more; to the left, less.
  void theSliderSetsTheTransparency() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* slider = ui.find(QStringLiteral("glassSlider"));
    QVERIFY(slider);
    const double before = prefs.glassTransparency();
    ui.drag(slider, QPointF(120, 0));
    QTRY_VERIFY(prefs.glassTransparency() > before);
    const double raised = prefs.glassTransparency();
    ui.drag(slider, QPointF(-200, 0));
    QTRY_VERIFY(prefs.glassTransparency() < raised);
    ui.shot(QStringLiteral("slider"));
  }

  // The theme, as three choices (the user's request of 2026-11-23: "cria um
  // modo claro"): a tap picks one, and the palette follows.
  void theThemeIsATap() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* light = ui.find(QStringLiteral("themeLight"));
    QQuickItem* dark = ui.find(QStringLiteral("themeDark"));
    QQuickItem* system = ui.find(QStringLiteral("themeSystem"));
    QVERIFY(light);
    QVERIFY(dark);
    QVERIFY(system);
    QCOMPARE(prefs.theme(), owl::core::Preferences::Dark);
    QVERIFY(dark->property("chosen").toBool());
    ui.tap(light);
    QTRY_COMPARE(prefs.theme(), owl::core::Preferences::Light);
    QTRY_VERIFY(light->property("chosen").toBool());
    QVERIFY(!dark->property("chosen").toBool());
    // An unchosen theme is framed in ash-500, the palette's borders.
    auto* frame = dark->property("background").value<QQuickItem*>();
    QVERIFY(frame);
    auto* border = frame->property("border").value<QObject*>();
    QVERIFY(border);
    QTRY_COMPARE(border->property("color").value<QColor>(),
                 owl::presentation::style::Colors::of(
                     owl::presentation::style::Colors::Ash500));
    // The slider isn't over the video: its handle is the theme's ink (navy),
    // not the player's white.
    QQuickItem* slider = ui.find(QStringLiteral("glassSlider"));
    QVERIFY(slider);
    QVERIFY(!slider->property("overVideo").toBool());
    auto* handle = slider->property("handle").value<QQuickItem*>();
    QVERIFY(handle);
    QTRY_COMPARE(handle->property("color").value<QColor>(),
                 owl::presentation::style::Colors::of(
                     owl::presentation::style::Colors::Navy));
    ui.shot(QStringLiteral("light"));
    ui.tap(system);
    QTRY_COMPARE(prefs.theme(), owl::core::Preferences::System);
    ui.tap(dark);
    QTRY_COMPARE(prefs.theme(), owl::core::Preferences::Dark);
  }

  // The two themes of 2026-12-23 ("Deixa como um tema", "tambem um tema
  // monocromatico preto e branco e cinza"): a tap picks each, its name whole.
  void neonAndGreysAreATap() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* vice = ui.find(QStringLiteral("themeViceCity"));
    QQuickItem* mono = ui.find(QStringLiteral("themeMonochrome"));
    QVERIFY(vice);
    QVERIFY(mono);
    for (const QQuickItem* choice : {vice, mono}) {
      const auto* label = choice->property("contentItem").value<QQuickItem*>();
      QVERIFY(label);
      QVERIFY(!label->property("truncated").toBool());
    }
    ui.tap(vice);
    QTRY_COMPARE(prefs.theme(), owl::core::Preferences::ViceCity);
    QTRY_VERIFY(vice->property("chosen").toBool());
    ui.tap(mono);
    QTRY_COMPARE(prefs.theme(), owl::core::Preferences::Monochrome);
    QTRY_VERIFY(mono->property("chosen").toBool());
    QVERIFY(!vice->property("chosen").toBool());
    ui.shot(QStringLiteral("monochrome"));
  }

  // No glass, nothing to see through: the slider is out of reach.
  void noGlassNoSlider() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("AppearanceSettings"),
                    {}));
    QQuickItem* slider = ui.find(QStringLiteral("glassSlider"));
    QVERIFY(slider);
    prefs.setGlass(false);
    QTRY_VERIFY(!slider->isEnabled());
    const double before = prefs.glassTransparency();
    ui.drag(slider, QPointF(120, 0));
    QCOMPARE(prefs.glassTransparency(), before);
  }
};

QTEST_MAIN(TestUiAppearance)
#include "tst_ui_appearance.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QMetaEnum>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include "colors.h"
#include "preferences.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

// The app's palette, the Vulkanic Ashes colours and only those, in one enum
// with both halves (the user's requests of 2026-11-23: "cria a classe
// colors…", "cria um modo claro", "coloca menos cores, só as listadas na
// paleta", "põe as cores dentro de um enum"): the theme picks the half, the
// player and what lies over pictures stay dark.
class TestColors : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // The palette's 47: the ash ramp's 9, the Vulkan tones' 8, the two
  // glasses, the light theme's ink, the 26 roles and the video's black; each
  // with both halves, none left invalid.
  void thePaletteIsTheEnum() {
    const QMetaEnum colors =
        QMetaEnum::fromType<owl::presentation::style::Colors::Color>();
    QCOMPARE(colors.keyCount(), 47);
    QCOMPARE(static_cast<int>(owl::presentation::style::Colors::kCount), 47);
    for (int i = 0; i < colors.keyCount(); ++i) {
      const auto color =
          static_cast<owl::presentation::style::Colors::Color>(colors.value(i));
      QVERIFY2(owl::presentation::style::Colors::pair(color).dark.isValid(),
               colors.key(i));
      QVERIFY2(owl::presentation::style::Colors::pair(color).light.isValid(),
               colors.key(i));
    }
  }

  // Dark at first: the ash ground and white ink.
  void darkFirst() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::Colors colors;
    QVERIFY(!colors.isLight());
    QCOMPARE(colors.mainColor(), QColor(0x13, 0x13, 0x13));
    QCOMPARE(colors.secondaryColor(), QColor(Qt::white));
    QCOMPARE(colors.activeColor(), colors.vulkanDeep());
  }

  // A tag's namespace chip: a Vulkan tone each, the same in both themes;
  // a general tag (or any other) the badge's.
  void tagColorsByNamespace() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::Colors colors;
    QCOMPARE(colors.tagColor(QStringLiteral("creator")), colors.vulkanViolet());
    QCOMPARE(colors.tagColor(QStringLiteral("series")), colors.vulkanIndigo());
    QCOMPARE(colors.tagColor(QStringLiteral("character")), colors.vulkanBlue());
    QCOMPARE(colors.tagColor(QStringLiteral("meta")), colors.vulkanDeep());
    QCOMPARE(colors.tagColor(QStringLiteral("rating")), colors.vulkanPlum());
    QCOMPARE(colors.tagColor(QString()), colors.badgeColor());
    prefs.setTheme(owl::core::Preferences::Light);
    QCOMPARE(colors.tagColor(QStringLiteral("creator")), colors.vulkanViolet());
  }

  // Light: the ramp inverted, navy ink, vulkan-mist for what is selected;
  // every colour says it changed.
  void lightInvertsTheRamp() {
    owl::core::Preferences prefs(nullptr);
    owl::presentation::style::Colors colors;
    QSignalSpy changed(&colors, &owl::presentation::style::Colors::changed);
    prefs.setTheme(owl::core::Preferences::Light);
    QCOMPARE(changed.count(), 1);
    QVERIFY(colors.isLight());
    QCOMPARE(colors.mainColor(), QColor(Qt::white));
    QCOMPARE(colors.secondaryColor(), colors.navy());
    QCOMPARE(colors.activeColor(), colors.vulkanMist());
    QCOMPARE(owl::presentation::style::Colors::of(
                 owl::presentation::style::Colors::Ash900),
             QColor(0x55, 0x55, 0x5b));
    // Text holds its contrast: the secondary text darker than the ground.
    QVERIFY(colors.secondaryTextColor().lightness() <
            colors.mainColor().lightness());
    // A press is the ink at a little alpha: navy in light.
    QCOMPARE(colors.pressedColor().rgb(), colors.navy().rgb());
  }

  // The player and what lies over pictures stay dark in light; the scrim
  // stays dark, only lighter.
  void thePlayerAndTheScrimsStayDark() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::Colors colors;
    const QColor dark_scrim = colors.dialogScrimColor();
    prefs.setTheme(owl::core::Preferences::Light);
    QCOMPARE(colors.playerColor(), QColor(0x13, 0x13, 0x13));
    // Behind the video: completely black, in both.
    QCOMPARE(colors.videoColor(), QColor(0, 0, 0));
    QCOMPARE(colors.overlayColor().red(), 2);
    QCOMPARE(colors.dialogScrimColor().red(), 2);
    QVERIFY(colors.dialogScrimColor().alphaF() < dark_scrim.alphaF());
    // What lies on those reads the dark half, the theme notwithstanding.
    QCOMPARE(colors.dark(owl::presentation::style::Colors::DimTextColor),
             QColor(0xbb, 0xbb, 0xbb));
    QVERIFY(colors.dark(owl::presentation::style::Colors::DimTextColor) !=
            colors.dimTextColor());
  }

  // The windows' tones are glass, the same logic in both themes: dark glass
  // in dark, clear glass (not white) in light, each with its own alpha.
  void theWindowsAreGlass() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::Colors colors;
    QCOMPARE(colors.drawerColor(), colors.darkGlass());
    QVERIFY(colors.drawerColor().alphaF() < 1);
    QVERIFY(colors.menuColor().alphaF() < 1);
    prefs.setTheme(owl::core::Preferences::Light);
    QCOMPARE(colors.drawerColor(), colors.clearGlass());
    QCOMPARE(colors.menuColor(), colors.clearGlass());
    QCOMPARE(colors.dialogColor(), colors.clearGlass());
    QCOMPARE(colors.clearGlass().rgb(), QColor(Qt::white).rgb());
    QVERIFY(colors.clearGlass().alphaF() < 1);
  }

  // Vice City (the user, 2026-12-23: "Deixa como um tema"): the dark one,
  // but what has played and the windows' glow end in its pink.
  void viceCityIsTheDarkOneInNeon() {
    owl::core::Preferences prefs(nullptr);
    const owl::presentation::style::Colors colors;
    const QColor ground = colors.mainColor();
    const QColor selected = colors.activeColor();
    const QColor purple = colors.playedEndColor();
    prefs.setTheme(owl::core::Preferences::ViceCity);
    QVERIFY(colors.neon() && !colors.isLight() && !colors.monochrome());
    QCOMPARE(colors.mainColor(), ground);
    QCOMPARE(colors.activeColor(), selected);
    QCOMPARE(colors.playedEndColor(), QColor(0xff, 0x4f, 0xb8));
    QCOMPARE(colors.glowEndColor(), colors.playedEndColor());
    prefs.setTheme(owl::core::Preferences::Dark);
    QVERIFY(!colors.neon());
    QCOMPARE(colors.playedEndColor(), purple);
  }

  // Monochrome (the user, 2026-12-23: "preto e branco e cinza"): not one
  // colour left but the errors' and the warnings', which mean something.
  void monochromeHasNoColour() {
    using owl::presentation::style::Colors;
    owl::core::Preferences prefs(nullptr);
    prefs.setTheme(owl::core::Preferences::Monochrome);
    QVERIFY(Colors::monochrome() && !Colors::lightTheme());
    const QMetaEnum colors = QMetaEnum::fromType<Colors::Color>();
    for (int i = 0; i < colors.keyCount(); ++i) {
      const auto role = static_cast<Colors::Color>(colors.value(i));
      if (role == Colors::ErrorColor || role == Colors::WarningColor) continue;
      if (role == Colors::Navy) continue;  // The light theme's ink only.
      const QColor color = Colors::of(role);
      QVERIFY2(color.red() == color.green() && color.green() == color.blue(),
               colors.key(i));
      QCOMPARE(Colors::darkOf(role), color);
    }
  }

  // The theme is kept, and an unknown one read back is the dark.
  void theThemeIsKept() {
    {
      owl::core::Preferences prefs(nullptr);
      prefs.setTheme(owl::core::Preferences::System);
    }
    {
      const owl::core::Preferences prefs(nullptr);
      QCOMPARE(prefs.theme(), owl::core::Preferences::System);
    }
    QSettings().setValue(QStringLiteral("prefs/theme"), 7);
    const owl::core::Preferences prefs(nullptr);
    QCOMPARE(prefs.theme(), owl::core::Preferences::Dark);
  }
};

QTEST_MAIN(TestColors)
#include "tst_colors.moc"

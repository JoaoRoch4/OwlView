// SPDX-License-Identifier: BSD-3-Clause

#include <QPointF>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>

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
    Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("AppearanceSettings"), {}));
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

  // The glass off: the blur's switch is off and out of reach, and the blur
  // preference itself is kept for when the glass comes back.
  void noGlassNoBlur() {
    Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("AppearanceSettings"), {}));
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
    Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("AppearanceSettings"), {}));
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

  // No glass, nothing to see through: the slider is out of reach.
  void noGlassNoSlider() {
    Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("AppearanceSettings"), {}));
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

// SPDX-License-Identifier: BSD-3-Clause

#include <QPointF>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "uiharness.h"

// Settings → Playback's sound boost (the user, 2026-12-23: "uma barrinha de
// amplificação nas configurações"), dragged as the finger does.
class TestUiSoundBoost : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  void theSliderSetsTheBoost() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"), QStringLiteral("SoundBoost"), {}));
    QQuickItem* slider = ui.find(QStringLiteral("soundBoostSlider"));
    QQuickItem* value = ui.find(QStringLiteral("soundBoostValue"));
    QVERIFY(slider && value);
    QCOMPARE(value->property("text").toString(), QStringLiteral("+6 dB"));
    // The knob starts in the middle, under the finger.
    ui.drag(slider, QPointF(100, 0));
    QTRY_VERIFY(prefs.soundBoost() > 6);
    ui.shot(QStringLiteral("louder"));
    ui.drag(slider, QPointF(-200, 0));
    QTRY_COMPARE(prefs.soundBoost(), 0.0);
    QCOMPARE(value->property("text").toString(), QStringLiteral("Off"));
  }
};

QTEST_MAIN(TestUiSoundBoost)
#include "tst_ui_soundboost.moc"

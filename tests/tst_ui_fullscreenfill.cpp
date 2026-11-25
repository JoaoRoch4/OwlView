// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

// Settings → Playback (the user's request, 2026-11-25): how a video fills
// the screen in full screen, three choices, picked by touch.
class TestUiFullScreenFill : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  void eachChoiceSetsThePreference() {
    Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("FullScreenFillChoice"), {}));
    QQuickItem* choice = ui.find(QStringLiteral("fullScreenFillChoice"));
    QVERIFY(choice);
    QCOMPARE(choice->property("current").toInt(), 1);  // The near shape.
    QCOMPARE(choice->property("options").toStringList().size(), qsizetype{3});
    const struct {
      int index;
      Preferences::FullScreenFill fill;
    } picks[] = {{0, Preferences::WholeVideo},
                 {2, Preferences::AlwaysFill},
                 {1, Preferences::NearShape}};
    for (const auto& pick : picks) {
      ui.tap(ui.find(QStringLiteral("fullScreenFillChoice-header")));
      QQuickItem* option = nullptr;
      QTRY_VERIFY((option = ui.find(QStringLiteral("fullScreenFillChoice-%1")
                                        .arg(pick.index))) != nullptr &&
                  option->isVisible());
      ui.tap(option);
      QTRY_COMPARE(prefs.fullScreenFill(), pick.fill);
      QTRY_COMPARE(choice->property("current").toInt(), pick.index);
    }
    ui.shot(QStringLiteral("fill-choice"));
  }
};

QTEST_MAIN(TestUiFullScreenFill)
#include "tst_ui_fullscreenfill.moc"

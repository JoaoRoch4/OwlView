// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QRectF>
#include <QRegularExpression>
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
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"),
                    QStringLiteral("FullScreenFillChoice"), {}));
    QQuickItem* choice = ui.find(QStringLiteral("fullScreenFillChoice"));
    QVERIFY(choice);
    QCOMPARE(choice->property("current").toInt(), 1);  // The near shape.
    QCOMPARE(choice->property("options").toStringList().size(), qsizetype{3});
    const struct {
      int index;
      owl::core::Preferences::FullScreenFill fill;
    } picks[] = {{0, owl::core::Preferences::WholeVideo},
                 {2, owl::core::Preferences::AlwaysFill},
                 {1, owl::core::Preferences::NearShape}};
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

  // The longest choice shown as the value (the user's print of 2026-11-28:
  // "Fill when its shape is close…" over the line under the label) keeps
  // to its side of the row: the label and its line keep most of the width,
  // and the value starts after them.
  void aLongValueStaysBesideTheLabel() {
    // A value that wraps sized the row while the row arranged it (the
    // phone's log, 2026-12-20): never again.
    QTest::failOnWarning(
        QRegularExpression(QStringLiteral("recursive rearrange")));
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QVERIFY(ui.load(QStringLiteral("Ui"),
                    QStringLiteral("FullScreenFillChoice"), {}));
    QQuickItem* header = ui.find(QStringLiteral("fullScreenFillChoice-header"));
    QQuickItem* texts = ui.find(QStringLiteral("fullScreenFillChoice-texts"));
    QQuickItem* value = ui.find(QStringLiteral("fullScreenFillChoice-value"));
    QVERIFY(header && texts && value);
    QTRY_VERIFY(texts->width() >= header->width() / 2);
    const QRectF text_box =
        texts->mapRectToScene(QRectF(0, 0, texts->width(), texts->height()));
    const QRectF value_box =
        value->mapRectToScene(QRectF(0, 0, value->width(), value->height()));
    QVERIFY2(
        value_box.left() >= text_box.right(),
        qPrintable(QStringLiteral("texts end at %1, the value starts at %2")
                       .arg(text_box.right())
                       .arg(value_box.left())));
    // The whole value inside the row, wrapped rather than cut.
    const QRectF row_box =
        header->mapRectToScene(QRectF(0, 0, header->width(), header->height()));
    QVERIFY(value_box.right() <= row_box.right() + 0.5);
    QVERIFY(value_box.bottom() <= row_box.bottom() + 0.5);
    ui.shot(QStringLiteral("fill-choice-long-value"));
  }
};

QTEST_MAIN(TestUiFullScreenFill)
#include "tst_ui_fullscreenfill.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QList>
#include <QQuickItem>
#include <QString>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "uiharness.h"

// The drawers' search box (SearchBox.qml).
class TestUiSearchBox : public QObject {
  Q_OBJECT

 private slots:
  // The user's print of 2026-11-18 08:11: the magnifier was "⌕" (U+2315),
  // which Android's fonts lack, and showed as an empty box. It is the
  // app's search icon now, and no text item draws that character.
  void theMagnifierIsTheSearchIcon() {
    UiHarness ui;
    QQuickItem* box =
        ui.load(QStringLiteral("MediaPlayer"), QStringLiteral("SearchBox"),
                {{QStringLiteral("hint"), QStringLiteral("Search Device")}});
    QVERIFY(box);
    QTRY_VERIFY(ui.find(QStringLiteral("searchGlyph")));
    QQuickItem* glyph = ui.find(QStringLiteral("searchGlyph"));
    QVERIFY(glyph->isVisible());
    QVERIFY2(glyph->property("source").toUrl().toString().endsWith(
                 QStringLiteral("icons/search.svg")),
             qPrintable(glyph->property("source").toUrl().toString()));
    // Inside the box, left of the hint.
    QVERIFY(glyph->x() < box->property("leftPadding").toReal());
    const QList<QQuickItem*> items = box->findChildren<QQuickItem*>();
    for (const QQuickItem* item : items) {
      QVERIFY(item->property("text").toString() != QStringLiteral("⌕"));
    }
    ui.shot(QStringLiteral("glyph"));
  }

  // The home screen's box has none, and its text starts at the edge.
  void withoutTheGlyphThereIsNone() {
    UiHarness ui;
    QQuickItem* box =
        ui.load(QStringLiteral("MediaPlayer"), QStringLiteral("SearchBox"),
                {{QStringLiteral("glyph"), false}});
    QVERIFY(box);
    QQuickItem* glyph = ui.find(QStringLiteral("searchGlyph"));
    QVERIFY(!glyph || !glyph->isVisible());
    QCOMPARE(box->property("leftPadding").toReal(), 12.0);
  }
};

QTEST_MAIN(TestUiSearchBox)
#include "tst_ui_searchbox.moc"

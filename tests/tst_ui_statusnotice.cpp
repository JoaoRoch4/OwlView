// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QSize>
#include <QTest>
#include <QVariant>

#include "uiharness.h"

// The notice over the player while a link resolves (StatusNotice.qml), in a
// window as narrow as ColorOS's floating one.
class TestUiStatusNotice : public QObject {
  Q_OBJECT

 private slots:
  // The user's print of 2026-11-16: "Resolvi / ng the / link…" at the
  // spinner's width. Its line keeps whole words, as wide as it needs.
  void aShortTextStaysOnOneLine() {
    UiHarness ui(QSize(300, 600));
    QVERIFY(ui.load(
        QStringLiteral("MediaPlayer"), QStringLiteral("StatusNotice"),
        {{QStringLiteral("text"), QStringLiteral("Resolving the link…")}}));
    QTRY_VERIFY(ui.find(QStringLiteral("statusLabel")));
    QQuickItem* label = ui.find(QStringLiteral("statusLabel"));
    QTRY_COMPARE(label->property("lineCount").toInt(), 1);
    QVERIFY(label->width() > 100);
    ui.shot(QStringLiteral("narrow"));
  }

  // A long one wraps within the window less its margins.
  void aLongTextWrapsWithinTheWindow() {
    UiHarness ui(QSize(300, 600));
    QVERIFY(ui.load(QStringLiteral("MediaPlayer"),
                    QStringLiteral("StatusNotice"),
                    {{QStringLiteral("text"),
                      QStringLiteral("Preparing yt-dlp (the first time "
                                     "takes a while)…")}}));
    QTRY_VERIFY(ui.find(QStringLiteral("statusLabel")));
    QQuickItem* label = ui.find(QStringLiteral("statusLabel"));
    QTRY_VERIFY(label->property("lineCount").toInt() > 1);
    QVERIFY(label->width() <= 300 - 48);
  }
};

QTEST_MAIN(TestUiStatusNotice)
#include "tst_ui_statusnotice.moc"

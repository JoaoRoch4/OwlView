// SPDX-License-Identifier: BSD-3-Clause

#include <QElapsedTimer>
#include <QMetaObject>
#include <QQuickItem>
#include <QString>
#include <QTest>

#include "uiharness.h"

// A short message at the bottom of a panel (Toast.qml): shown, it stays
// ToastAnim's time for its length (2.6 s for a few words, up to 3.2 s) and
// goes by itself.
class TestUiToast : public QObject {
  Q_OBJECT

 private slots:
  void aFewWordsStayAWhile() {
    UiHarness ui;
    QQuickItem* toast =
        ui.load(QStringLiteral("MediaPlayer"), QStringLiteral("Toast"), {});
    QVERIFY(toast);
    QVERIFY(!toast->isVisible());
    QElapsedTimer clock;
    clock.start();
    QVERIFY(QMetaObject::invokeMethod(toast, "show",
                                      Q_ARG(QString, QStringLiteral("Added"))));
    QVERIFY(toast->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!toast->isVisible(), 5000);
    // Its 2.6 s, not at once.
    QVERIFY2(clock.elapsed() >= 2300,
             qPrintable(QString::number(clock.elapsed())));
  }
};

QTEST_MAIN(TestUiToast)
#include "tst_ui_toast.moc"

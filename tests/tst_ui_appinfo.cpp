// SPDX-License-Identifier: BSD-3-Clause

// The technical info (the home rail's Info): the info window with AppInfo's
// sections and no file.

#include <QClipboard>
#include <QGuiApplication>
#include <QQuickItem>
#include <QString>
#include <QTest>
#include <QVariant>

#include "appinfo.h"
#include "preferences.h"
#include "uiharness.h"

namespace ui = owl::presentation::ui;

class TestUiAppInfo : public QObject {
  Q_OBJECT

  owl::core::Preferences prefs_{nullptr};

  // The window's names count the extra sections from 100 (inforeader.cpp).
  static QString textOf(const UiHarness& harness, const char* name) {
    const QQuickItem* item = harness.find(QLatin1String(name));
    return item && item->isVisible() ? item->property("text").toString()
                                     : QString();
  }

 private slots:
  void theSectionsAreThePage() {
    const QList<ui::InfoSection> sections =
        ui::AppInfo::sectionsOf(
            {QStringLiteral("app: com.rocha.owlview, API 36 to 37"),
             QStringLiteral("qt: 6.12.1, built for arm64"),
             QStringLiteral("phone: OPPO CPH2727"),
             QStringLiteral("cpu: arm64, 4 × 2.11 GHz + 4 × 2.02 GHz"),
             QStringLiteral("memory: 5.7 GB, 2.4 GB free"),
             QStringLiteral("storage: 110.0 GB, 40.0 GB free"),
             QStringLiteral("android: Android 16, API 36.0"),
             QStringLiteral("gpu: Qualcomm Adreno (TM) 610"),
             QStringLiteral("gpu extensions: GL_A GL_B")}) +
        ui::AppInfo::librarySections(
            {{.name = QStringLiteral("opus"),
              .version = QStringLiteral("1.6.1"),
              .licence = QStringLiteral("BSD-3-Clause"),
              .url = {}}});
    UiHarness harness;
    QObject* window = harness.loadPopup(
        QStringLiteral("Ui"), QStringLiteral("InfoWindow"),
        {{QStringLiteral("alone"), true},
         {QStringLiteral("heading"), QStringLiteral("Technical info")},
         {QStringLiteral("extra"), QVariant::fromValue(sections)}});
    QVERIFY(window);
    QMetaObject::invokeMethod(window, "open");
    QTRY_COMPARE(textOf(harness, "infoValue-101-0"),
                 QStringLiteral("OPPO CPH2727"));
    harness.shot(QStringLiteral("open"));
    QCOMPARE(textOf(harness, "infoHeading"), QStringLiteral("Technical info"));
    const QQuickItem* empty = harness.find(QStringLiteral("infoEmpty"));
    QVERIFY(empty && !empty->isVisible());
    // The long ones start closed; a tap opens the libraries.
    QVERIFY(textOf(harness, "infoValue-104-0").isEmpty());
    QVERIFY(textOf(harness, "infoValue-105-0").isEmpty());
    // Every line, at once, for a report.
    harness.tap(harness.find(QStringLiteral("infoCopyAll")));
    const QString copied = QGuiApplication::clipboard()->text();
    QVERIFY(copied.contains(QStringLiteral("Adreno (TM) 610")));
    QVERIFY(copied.contains(QStringLiteral("1.6.1")));
  }

  // While Android is asked, the window says nothing is missing.
  void gatheringIsNotEmpty() {
    UiHarness harness;
    QObject* window = harness.loadPopup(
        QStringLiteral("Ui"), QStringLiteral("InfoWindow"),
        {{QStringLiteral("alone"), true}, {QStringLiteral("gathering"), true}});
    QVERIFY(window);
    QMetaObject::invokeMethod(window, "open");
    QTRY_VERIFY(window->property("opened").toBool());
    const QQuickItem* empty = harness.find(QStringLiteral("infoEmpty"));
    QVERIFY(!empty || !empty->isVisible());
    window->setProperty("gathering", false);
    QTRY_VERIFY(harness.find(QStringLiteral("infoEmpty"))->isVisible());
  }
};

QTEST_MAIN(TestUiAppInfo)
#include "tst_ui_appinfo.moc"

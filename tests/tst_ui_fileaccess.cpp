// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QString>
#include <QTest>

#include "preferences.h"
#include "uiharness.h"

// The file browser's notice while a folder is closed (FileAccessNotice.qml):
// its button asks for the access, or starts the app again when that is what a
// USB drive waits for, and goes when neither would open the drive.
class TestUiFileAccess : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void theButtonDoesWhatIsMissing() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* notice =
        ui.load(QStringLiteral("Ui"), QStringLiteral("FileAccessNotice"), {});
    QVERIFY(notice);
    QSignalSpy access(notice, SIGNAL(accessTapped()));
    QSignalSpy restart(notice, SIGNAL(restartTapped()));
    QQuickItem* button = ui.find(QStringLiteral("fileAccessButton"));
    QQuickItem* text = ui.find(QStringLiteral("fileAccessText"));
    QVERIFY(button);
    QVERIFY(text);

    ui.tap(button);
    QTRY_COMPARE(access.count(), 1);
    QCOMPARE(restart.count(), 0);

    const QString asking = text->property("text").toString();
    notice->setProperty("needsRestart", true);
    QVERIFY(text->property("text").toString() != asking);
    ui.tap(button);
    QTRY_COMPARE(restart.count(), 1);
    QCOMPARE(access.count(), 1);

    notice->setProperty("needsRestart", false);
    notice->setProperty("driveRefused", true);
    QVERIFY(!button->isVisible());
    QVERIFY(text->property("text").toString() != asking);
  }
};

QTEST_MAIN(TestUiFileAccess)
#include "tst_ui_fileaccess.moc"

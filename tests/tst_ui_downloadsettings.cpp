// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "downloadmanager.h"
#include "preferences.h"
#include "uiharness.h"

// Settings → Downloads' "Downloads at a time" (DownloadsAtATime.qml) and the
// Downloads tab's combo, on one DownloadManager (the user, 2026-12-27: "do
// lado do download e na página de configurações também").
class TestUiDownloadSettings : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
    QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .removeRecursively();
    QDir().mkpath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }

  // The row says 2 until a choice; 6 chosen there, the tab says it too.
  void settingsComboSetsTheTabs() {
    const owl::core::Preferences prefs{nullptr};  // The app's singleton.
    owl::jobs::DownloadManager downloads;
    {
      UiHarness ui;
      QVERIFY(ui.load(
          QStringLiteral("Ui"), QStringLiteral("DownloadsAtATime"),
          {{QStringLiteral("downloads"), QVariant::fromValue(&downloads)}}));
      QQuickItem* value =
          ui.find(QStringLiteral("downloadsMaxRunning-combo-value"));
      QVERIFY(value);
      QCOMPARE(value->property("text").toString(), QStringLiteral("2"));
      ui.tap(ui.find(QStringLiteral("downloadsMaxRunning-combo")));
      QQuickItem* six = nullptr;
      QTRY_VERIFY((six = ui.find(QStringLiteral(
                       "downloadsMaxRunning-combo-5"))) != nullptr);
      ui.tap(six);
      QTRY_COMPARE(downloads.property("maxRunning").toInt(), 6);
      QTRY_COMPARE(value->property("text").toString(), QStringLiteral("6"));
    }
    UiHarness tab;
    QQuickItem* view = tab.load(
        QStringLiteral("Ui"), QStringLiteral("DownloadsView"),
        {{QStringLiteral("downloads"), QVariant::fromValue(&downloads)}});
    QVERIFY(view);
    view->setHeight(tab.view().height());
    QQuickItem* words = tab.find(QStringLiteral("dlMaxRunning-value"));
    QVERIFY(words);
    QCOMPARE(words->property("text").toString(), QStringLiteral("6 at a time"));
  }
};

QTEST_MAIN(TestUiDownloadSettings)
#include "tst_ui_downloadsettings.moc"

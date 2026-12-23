// SPDX-License-Identifier: BSD-3-Clause

#include <QQuickItem>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QVariant>
#include <atomic>

#include "appaccess.h"
#include "preferences.h"
#include "uiharness.h"

using owl::android::app::AppAccess;

namespace {

std::atomic<bool> granted = false;
QStringList requested;

bool answer(const char* /*key*/) { return granted; }
void note(const QString& key) { requested << key; }

}  // namespace

// The Permissions rows (AccessSettings.qml), as the finger uses them.
class TestUiAccessSettings : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    granted = false;
    requested.clear();
  }

  // The accesses of 2026-12-23 are rows of the menu, and a tap on one asks
  // Android for that one and no other.
  void aTapAsksForItsAccess_data() {
    QTest::addColumn<QString>("key");
    for (const char* key :
         {"externalStorage", "bubbles", "liveUpdates", "nearby"}) {
      QTest::newRow(key) << QString::fromLatin1(key);
    }
  }

  void aTapAsksForItsAccess() {
    QFETCH(const QString, key);
    const owl::core::Preferences prefs(nullptr);  // What the rows' looks read.
    AppAccess access(&answer, &note);
    UiHarness ui(QSize(360, 1600));  // Every row in the window at once.
    QVERIFY(
        ui.load(QStringLiteral("Ui"), QStringLiteral("AccessSettings"),
                {{QStringLiteral("access"), QVariant::fromValue(&access)}}));
    QQuickItem* row = ui.find(QStringLiteral("access-") + key);
    QVERIFY(row);
    QVERIFY(!row->property("on").toBool());
    ui.tap(row);
    QCOMPARE(requested, QStringList(key));
    // Asked, not granted yet: the switch waits for Android's answer.
    QVERIFY(!row->property("on").toBool());
    granted = true;
    access.refresh();  // Back from Android's screen.
    QTRY_VERIFY(
        ui.find(QStringLiteral("access-") + key)->property("on").toBool());
  }
};

QTEST_MAIN(TestUiAccessSettings)
#include "tst_ui_accesssettings.moc"

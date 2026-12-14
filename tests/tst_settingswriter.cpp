// SPDX-License-Identifier: BSD-3-Clause

#include <QSettings>
#include <QString>
#include <QTest>

#include "settingswriter.h"

// The small settings (TileLayout's views, HomeFeed's order) written off the
// GUI thread (the user, 2026-12-14: "passa o TileLayout e o HomeFeed pro
// Worker também"): on the live SettingsWriter's thread, in order; with
// none (a test, a host tool), at once on the caller's.
class TestSettingsWriter : public QObject {
  Q_OBJECT

 private slots:
  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  void withoutAWriterItWritesInPlace() {
    owl::core::SettingsWriter::write(QStringLiteral("test/a"), 1);
    QVERIFY(!owl::core::SettingsWriter::threadRan());
    QCOMPARE(QSettings().value(QStringLiteral("test/a")).toInt(), 1);
  }

  void aLiveWriterWritesOnItsThreadInOrder() {
    const owl::core::SettingsWriter writer;
    owl::core::SettingsWriter::write(QStringLiteral("test/a"), 1);
    owl::core::SettingsWriter::write(QStringLiteral("test/a"), 2);
    owl::core::SettingsWriter::write(QStringLiteral("test/b"), true);
    owl::core::SettingsWriter::flush();
    QVERIFY(owl::core::SettingsWriter::threadRan());
    QSettings settings;
    QCOMPARE(settings.value(QStringLiteral("test/a")).toInt(), 2);
    QCOMPARE(settings.value(QStringLiteral("test/b")).toBool(), true);
  }

  void theWriterWritesWhatIsQueuedBeforeItGoes() {
    {
      const owl::core::SettingsWriter writer;
      for (int i = 0; i <= 50; ++i) {
        owl::core::SettingsWriter::write(QStringLiteral("test/c"), i);
      }
    }
    QCOMPARE(QSettings().value(QStringLiteral("test/c")).toInt(), 50);
    QVERIFY(!owl::core::SettingsWriter::threadRan());  // Gone with it.
  }
};

QTEST_GUILESS_MAIN(TestSettingsWriter)
#include "tst_settingswriter.moc"

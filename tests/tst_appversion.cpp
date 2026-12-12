// SPDX-License-Identifier: BSD-3-Clause

#include <QFile>
#include <QString>
#include <QTest>

#include "appversion.h"

// The app's version (the user's request of 2026-11-28: from 0.0.90, one
// step up with every change): the one in VERSION, Android's versionCode
// growing with it, and the info card's App section.
class TestAppVersion : public QObject {
  Q_OBJECT

 private slots:
  // The version the build was configured with is VERSION's.
  void theVersionIsTheFiles() {
    QFile file(QString::fromUtf8(QT_TESTCASE_SOURCEDIR) +
               QStringLiteral("/../VERSION"));
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString written = QString::fromLatin1(file.readLine()).trimmed();
    QCOMPARE(owl::core::appversion::version(), written);
    QVERIFY(owl::core::appversion::code(written) > 0);
  }

  void theCodeGrowsWithTheVersion() {
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.0.90")), 90);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.0.91")), 91);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.1.0")), 1000);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("1.2.3")), 1002003);
    // Each step up is a larger code, past the installed 1.0's 1.
    QVERIFY(owl::core::appversion::code(QStringLiteral("0.0.90")) > 1);
    QVERIFY(owl::core::appversion::code(QStringLiteral("0.0.999")) <
            owl::core::appversion::code(QStringLiteral("0.1.0")));
    QVERIFY(owl::core::appversion::code(QStringLiteral("0.999.999")) <
            owl::core::appversion::code(QStringLiteral("1.0.0")));
    // A pre-release suffix (the user, 2026-12-12: "o owlview agora é
    // 0.1.0b", written 0.1.0-beta) is a name only: the code is the numbers'.
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.1.0-beta")), 1000);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.1.1-beta")), 1001);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("1.2.3-rc.1")),
             1002003);
  }

  void notAVersionHasNoCode() {
    QCOMPARE(owl::core::appversion::code(QString()), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("1.0")), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("1.0.0.0")), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.0.x")), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.0.+1")), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.0.1000")), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.1000.0")), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.1.0b")), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.1.0-")), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.1.0-be ta")), -1);
    QCOMPARE(owl::core::appversion::code(QStringLiteral("0.x-beta")), -1);
  }

  // The info card: an App section with the version.
  void theInfoCardShowsIt() {
    const owl::presentation::ui::InfoSection app =
        owl::core::appversion::section(QStringLiteral("0.0.90"));
    QCOMPARE(app.title, QStringLiteral("App"));
    QCOMPARE(app.rows.size(), qsizetype{1});
    QCOMPARE(app.rows.at(0).label, QStringLiteral("Version"));
    QCOMPARE(app.rows.at(0).value, QStringLiteral("0.0.90"));
  }
};

QTEST_GUILESS_MAIN(TestAppVersion)
#include "tst_appversion.moc"

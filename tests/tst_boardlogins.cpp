// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include "boardlogins.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
namespace {

const QString kSite = QStringLiteral("rule34.xxx");
const QString kKey = QStringLiteral("0123456789abcdef0123456789abcdef");

QString boardsFile() {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         QStringLiteral("/boards.json");
}

}  // namespace

class TestBoardLogins : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
  void init() { QFile::remove(boardsFile()); }

  // As rule34's options page shows it, with the & first or not, the two in
  // either order.
  void apiKeyLine() {
    const auto both = owl::connection::gallery::parseApiKeyLine(
        QStringLiteral("&api_key=") + kKey + QStringLiteral("&user_id=42"));
    QVERIFY(both.has_value());
    QCOMPARE(both->first, kKey);
    QCOMPARE(both->second, QStringLiteral("42"));
    const auto reversed = owl::connection::gallery::parseApiKeyLine(
        QStringLiteral("user_id=7&api_key=") + kKey);
    QVERIFY(reversed.has_value());
    QCOMPARE(reversed->second, QStringLiteral("7"));
    QVERIFY(!owl::connection::gallery::parseApiKeyLine(
                 QStringLiteral("&api_key=") + kKey)
                 .has_value());
    QVERIFY(!owl::connection::gallery::parseApiKeyLine(QStringLiteral("hello"))
                 .has_value());
  }

  void cookieHeader() {
    const QString header =
        QStringLiteral("user_id=42; pass_hash=abc; cf_clearance=x");
    QCOMPARE(owl::connection::gallery::parseCookieHeader(header),
             std::optional<QString>(header));
    QCOMPARE(owl::connection::gallery::parseCookieHeader(
                 QStringLiteral("Cookie: ") + header),
             std::optional<QString>(header));
    QVERIFY(!owl::connection::gallery::parseCookieHeader(
                 QStringLiteral("user_id=42"))
                 .has_value());
    QVERIFY(
        !owl::connection::gallery::parseCookieHeader(QString()).has_value());
  }

  void keptAcrossRuns() {
    {
      owl::connection::gallery::BoardLogins logins;
      QSignalSpy changed(&logins,
                         &owl::connection::gallery::BoardLogins::changed);
      QVERIFY(logins.setApiKey(kSite, QStringLiteral("&api_key=") + kKey +
                                          QStringLiteral("&user_id=42")));
      QVERIFY(
          logins.setCookie(kSite, QStringLiteral("user_id=42; pass_hash=abc")));
      QCOMPARE(changed.count(), 2);
      QCOMPARE(owl::connection::gallery::BoardLogins::instance(), &logins);
    }
    owl::connection::gallery::BoardLogins again;
    QVERIFY(again.hasApiKey(kSite));
    QVERIFY(again.hasCookie(kSite));
    const owl::connection::gallery::BoardLogin login = again.loginFor(kSite);
    QCOMPARE(login.apiKey, kKey);
    QCOMPARE(login.userId, QStringLiteral("42"));
    QCOMPARE(login.cookie, QStringLiteral("user_id=42; pass_hash=abc"));
    QVERIFY(again.loginFor(QStringLiteral("gelbooru.com")).isEmpty());
    again.clearCookie(kSite);
    QVERIFY(!again.hasCookie(kSite));
    QVERIFY(again.hasApiKey(kSite));
  }

  // Secrets: the file is its owner's alone.
  void fileIsPrivate() {
    {
      owl::connection::gallery::BoardLogins logins;
      QVERIFY(
          logins.setCookie(kSite, QStringLiteral("user_id=42; pass_hash=abc")));
    }
    QVERIFY(QFile::exists(boardsFile()));
    QCOMPARE(QFile::permissions(boardsFile()) &
                 (QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther |
                  QFile::WriteOther),
             QFileDevice::Permissions());
  }

  void badInputKeepsTheOld() {
    owl::connection::gallery::BoardLogins logins;
    QVERIFY(logins.setApiKey(kSite, QStringLiteral("&api_key=") + kKey +
                                        QStringLiteral("&user_id=42")));
    QVERIFY(!logins.setApiKey(kSite, QStringLiteral("not a key")));
    QCOMPARE(logins.loginFor(kSite).apiKey, kKey);
    QVERIFY(!logins.setCookie(kSite, QStringLiteral("nope")));
    QVERIFY(!logins.hasCookie(kSite));
  }
};

QTEST_GUILESS_MAIN(TestBoardLogins)
#include "tst_boardlogins.moc"

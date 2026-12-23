// SPDX-License-Identifier: BSD-3-Clause

#include <QSet>
#include <QString>
#include <QTest>

#include "localaddress.h"

using owl::core::LocalAddress;

// Where the app's own servers are (the user, 2026-12-23: "em vez de ficar uma
// porta fixa no código").
class TestLocalAddress : public QObject {
  Q_OBJECT

 private slots:
  // Each draw is the phone's own, no two alike, and reads back.
  void drawsTheLoopbacksOwn() {
    QSet<QString> seen;
    for (int i = 0; i < 1000; ++i) {
      const LocalAddress address = LocalAddress::draw();
      QVERIFY(address.host.startsWith(QStringLiteral("127.")));
      QVERIFY(address.host != QStringLiteral("127.0.0.1"));
      QVERIFY(address.port >= 10000);
      QCOMPARE(LocalAddress::parse(address.text()), address);
      seen.insert(address.text());
    }
    QVERIFY(seen.size() > 990);
  }

  void readsNothingElse_data() {
    QTest::addColumn<QString>("text");
    for (const char* text :
         {"", "127.4.5.6", "127.4.5.6:", "127.4.5.6:0", "127.4.5.6:70000",
          "127.4.5.256:8000", "192.168.0.2:8000", "0.0.0.0:8000",
          "127.4.5.6:8000 ", "Q7wK2mPz"}) {
      QTest::newRow(text) << QString::fromLatin1(text);
    }
  }

  void readsNothingElse() {
    QFETCH(const QString, text);
    QVERIFY(LocalAddress::parse(text).host.isEmpty());
  }

  void drawsSecrets() {
    const QString secret = owl::core::drawSecret();
    QCOMPARE(secret.size(), 24);
    QVERIFY(secret != owl::core::drawSecret());
    for (const QChar c : secret) {
      QVERIFY2(c.isLetterOrNumber() && c.unicode() < 0x80, qPrintable(secret));
      QVERIFY2(!QStringLiteral("0O1lI").contains(c), qPrintable(secret));
    }
  }
};

QTEST_GUILESS_MAIN(TestLocalAddress)
#include "tst_localaddress.moc"

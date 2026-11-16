// SPDX-License-Identifier: BSD-3-Clause

#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>

#include "appaccess.h"

class TestAppAccess : public QObject {
  Q_OBJECT

 private slots:
  // Every access the user asked for, the gallery's first, each named and
  // explained.
  void listsEveryAccess() {
    const AppAccess access;
    QStringList keys;
    for (const AccessItem& item : access.items()) {
      keys << item.key;
      QVERIFY2(!item.title.isEmpty(), qPrintable(item.key));
      QVERIFY2(!item.detail.isEmpty(), qPrintable(item.key));
    }
    // Battery optimization and the background restriction next: ColorOS
    // stops the app in the background while either is on.
    QCOMPARE(keys,
             QStringList(
                 {QStringLiteral("media"), QStringLiteral("battery"),
                  QStringLiteral("background"), QStringLiteral("allFiles"),
                  QStringLiteral("manageMedia"),
                  QStringLiteral("writeSettings"), QStringLiteral("usage"),
                  QStringLiteral("overlay"), QStringLiteral("pictureInPicture"),
                  QStringLiteral("wifi"), QStringLiteral("shizuku")}));
  }

  // Off Android every one is held, and asking changes nothing.
  void offAndroidAllAreGranted() {
    AppAccess access;
    for (const AccessItem& item : access.items()) {
      QVERIFY2(item.granted, qPrintable(item.key));
    }
    QSignalSpy changed(&access, &AppAccess::itemsChanged);
    access.request(QStringLiteral("overlay"));
    access.request(QStringLiteral("no-such-access"));
    access.refresh();
    QCOMPARE(changed.count(), 0);  // Nothing changed: no signal.
  }
};

QTEST_GUILESS_MAIN(TestAppAccess)
#include "tst_appaccess.moc"

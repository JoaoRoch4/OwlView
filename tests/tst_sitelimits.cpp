// SPDX-License-Identifier: BSD-3-Clause
// Prioritize downloads: a site that refuses (429, Cloudflare) gets half the
// connections it had, at least one, and the download goes back in the queue.
#include <QObject>
#include <QTest>

#include "jobs/sitelimits.h"

class TestSiteLimits : public QObject {
  Q_OBJECT

 private slots:
  void halvesAndOnlyLowers() {
    owl::jobs::SiteLimits limits;
    QCOMPARE(limits.limitOf("a"), 6);
    limits.refused("a", 4);
    QCOMPARE(limits.limitOf("a"), 2);
    limits.refused("a", 1);
    QCOMPARE(limits.limitOf("a"), 1);
    limits.refused("a", 6);  // Only lowers.
    QCOMPARE(limits.limitOf("a"), 1);
    QVERIFY(!limits.allows("a", 1));
    QVERIFY(limits.allows("a", 0));
    QVERIFY(limits.allows("b", 5));
    limits.clear();
    QCOMPARE(limits.limitOf("a"), 6);
  }

  void refusals() {
    using owl::jobs::isRefusal;
    QVERIFY(isRefusal(
        "ERROR: [youtube] x: Unable to download webpage: HTTP Error 429: Too "
        "Many Requests"));
    QVERIFY(
        isRefusal("HttpError: '429 Too Many Requests' for 'https://x.test/'"));
    QVERIFY(isRefusal("The requested URL returned error: 429"));
    QVERIFY(isRefusal("Cloudflare challenge"));
    QVERIFY(!isRefusal("HTTP Error 404: Not Found"));
    QVERIFY(!isRefusal(""));
  }
};

QTEST_GUILESS_MAIN(TestSiteLimits)
#include "tst_sitelimits.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>
#include <QUrl>

#include "linkname.h"

class TestLinkName : public QObject {
  Q_OBJECT

 private slots:
  // rule34video's get_file links (2026-11-16): the path ends in "/" and the
  // name is in the query; the app showed the whole URL as the name.
  void theQueryNamesTheFile() {
    QCOMPARE(owl::connection::link::linkFileName(QUrl(QStringLiteral(
                 "https://rule34video.com/get_file/58/0554ec4e606797f108770fc7"
                 "f4ce21d0/3127000/3127200/3127200_1080p.mp4/?v-acctoken=NDM&"
                 "download=true&download_filename=goddess-i-hmv-pmv-eolora_"
                 "1080p.mp4"))),
             QStringLiteral("goddess-i-hmv-pmv-eolora_1080p.mp4"));
    QCOMPARE(owl::connection::link::linkFileName(QUrl(QStringLiteral(
                 "https://x.test/get?id=1&filename=clip%20one.webm"))),
             QStringLiteral("clip one.webm"));
  }

  void elseThePathsLastSegment() {
    // rule34.xxx's video links: a file and a number as the query.
    QCOMPARE(owl::connection::link::linkFileName(QUrl(QStringLiteral(
                 "https://api-cdn-mp4.rule34.xxx/images/1234/abcd.mp4?5678"))),
             QStringLiteral("abcd.mp4"));
    QCOMPARE(owl::connection::link::linkFileName(
                 QUrl(QStringLiteral("https://x.test/a/b/c.mp4/?t=1"))),
             QStringLiteral("c.mp4"));
    QCOMPARE(owl::connection::link::linkFileName(
                 QUrl(QStringLiteral("https://x.test/a%20b.mp4"))),
             QStringLiteral("a b.mp4"));
    QCOMPARE(owl::connection::link::linkFileName(QUrl(QStringLiteral(
                 "https://www.youtube.com/watch?v=wTP2RUD_cL0"))),
             QStringLiteral("watch"));
  }

  void noneWhenThereIsNone() {
    QVERIFY(owl::connection::link::linkFileName(
                QUrl(QStringLiteral("https://x.test/")))
                .isEmpty());
    QVERIFY(owl::connection::link::linkFileName(
                QUrl(QStringLiteral("https://x.test")))
                .isEmpty());
  }

  // A download is saved under this name: a query can't point it elsewhere.
  void onlyEverAName() {
    QCOMPARE(owl::connection::link::linkFileName(QUrl(QStringLiteral(
                 "https://x.test/f?download_filename=..%2F..%2Fx.mp4"))),
             QStringLiteral("x.mp4"));
  }

  // A picture downloaded by libcurl is saved under its link's name, with
  // what Android's shared storage refuses turned into _.
  void aSafeNameForTheStorage() {
    QCOMPARE(owl::connection::link::storageSafeName(QStringLiteral("a:b?.jpg")),
             QStringLiteral("a_b_.jpg"));
    QCOMPARE(
        owl::connection::link::storageSafeName(QStringLiteral("\\/:*?\"<>|")),
        QStringLiteral("_________"));
    QCOMPARE(owl::connection::link::storageSafeName(
                 QStringLiteral("plain name.gif")),
             QStringLiteral("plain name.gif"));
  }
};

QTEST_GUILESS_MAIN(TestLinkName)
#include "tst_linkname.moc"

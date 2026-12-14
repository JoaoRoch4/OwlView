// SPDX-License-Identifier: BSD-3-Clause

#include <QTemporaryFile>
#include <QTest>

#include "postname.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
namespace {

namespace post = owl::library::post;

/** An md5 that starts with digits, as half of rule34's do. */
const QString kMd5 = QStringLiteral("12ab56789abcdef0123456789abcdef0");

}  // namespace

class TestPostName : public QObject {
  Q_OBJECT

 private slots:
  void names_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("id");
    QTest::addColumn<QString>("md5");
    QTest::addColumn<bool>("weak");
    const QString none;

    // The names the user's tools write.
    QTest::newRow("gallery-dl")
        << QStringLiteral("rule34_1234567_") + kMd5 + QStringLiteral(".mp4")
        << QStringLiteral("1234567") << kMd5 << false;
    QTest::newRow("script's download")
        << QStringLiteral("rule34_1234567.mp4") << QStringLiteral("1234567")
        << none << false;
    QTest::newRow("yt-dlp with the script's title")
        << QStringLiteral("rule34 1234567 [") + kMd5 + QStringLiteral("].mp4")
        << QStringLiteral("1234567") << kMd5 << false;
    QTest::newRow("site's file")
        << kMd5 + QStringLiteral(".jpeg") << none << kMd5 << false;
    QTest::newRow("sample")
        << QStringLiteral("sample_") + kMd5 + QStringLiteral(".jpg") << none
        << kMd5 << false;
    QTest::newRow("thumbnail")
        << QStringLiteral("thumbnail_") + kMd5 + QStringLiteral(".jpg") << none
        << kMd5 << false;
    QTest::newRow("md5 in capitals")
        << kMd5.toUpper() + QStringLiteral(".png") << none << kMd5 << false;

    // Other ways people write rule34 and a number.
    QTest::newRow("site and dash")
        << QStringLiteral("rule34.xxx - 1234567.webm")
        << QStringLiteral("1234567") << none << false;
    QTest::newRow("Rule 34 and hash")
        << QStringLiteral("Rule 34 #1234567.jpg") << QStringLiteral("1234567")
        << none << false;
    QTest::newRow("r34") << QStringLiteral("r34-1234567.gif")
                         << QStringLiteral("1234567") << none << false;
    QTest::newRow("post word") << QStringLiteral("rule34_post_1234567.png")
                               << QStringLiteral("1234567") << none << false;
    QTest::newRow("id word") << QStringLiteral("RULE34 id 1234567.mp4")
                             << QStringLiteral("1234567") << none << false;
    QTest::newRow("dot and number")
        << QStringLiteral("rule34.1234567.jpg") << QStringLiteral("1234567")
        << none << false;
    QTest::newRow("post's link as a name")
        << QStringLiteral(
               "https___rule34.xxx_index.php_page=post&s=view&id=1234567.mp4")
        << QStringLiteral("1234567") << none << false;
    QTest::newRow("a copy's suffix")
        << QStringLiteral("rule34_1234567 (1).mp4") << QStringLiteral("1234567")
        << none << false;

    // A number alone: weak.
    QTest::newRow("digits") << QStringLiteral("1234567.mp4")
                            << QStringLiteral("1234567") << none << true;
    QTest::newRow("digits, a copy")
        << QStringLiteral("1234567 (2).mp4") << QStringLiteral("1234567")
        << none << true;

    // Nothing of a rule34 post.
    QTest::newRow("camera")
        << QStringLiteral("IMG_20261214_102000.jpg") << none << none << false;
    QTest::newRow("screenshot")
        << QStringLiteral("Screenshot_2026-12-14-10-20-00-123.png") << none
        << none << false;
    QTest::newRow("milliseconds")
        << QStringLiteral("1765707600000.jpg") << none << none << false;
    QTest::newRow("few digits")
        << QStringLiteral("1234.jpg") << none << none << false;
    QTest::newRow("sha-256")
        << kMd5 + kMd5 + QStringLiteral(".jpg") << none << none << false;
    QTest::newRow("gelbooru")
        << QStringLiteral("gelbooru_1234567.jpg") << none << none << false;
    QTest::newRow("safebooru's gallery-dl name: only the md5")
        << QStringLiteral("safebooru_1234567_") + kMd5 + QStringLiteral(".jpg")
        << none << kMd5 << false;
    QTest::newRow("rule34video")
        << QStringLiteral("rule34video_1234567.mp4") << none << none << false;
    QTest::newRow("rule34.paheal")
        << QStringLiteral("rule34.paheal_1234567.jpg") << none << none << false;
    QTest::newRow("a word around r34")
        << QStringLiteral("car34_1234567.jpg") << none << none << false;
    QTest::newRow("md5 right after the site")
        << QStringLiteral("rule34_") + kMd5 + QStringLiteral(".jpg") << none
        << kMd5 << false;
    QTest::newRow("id= without rule34")
        << QStringLiteral("page=post&s=view&id=1234567.html") << none << none
        << false;
  }

  void names() {
    QFETCH(QString, name);
    QFETCH(QString, id);
    QFETCH(QString, md5);
    QFETCH(bool, weak);
    const post::NamedPost named = post::postNamed(name);
    QCOMPARE(named.id, id);
    QCOMPARE(named.md5, md5);
    QCOMPARE(named.weak, weak);
  }

  void postFileByItsMd5() {
    QTemporaryFile file;
    QVERIFY(file.open());
    file.write("hello\n");
    file.close();
    // md5sum of "hello\n".
    QVERIFY(post::isPostFile(
        file.fileName(), QStringLiteral("b1946ac92492d2347c6235b4d2611184")));
    QVERIFY(post::isPostFile(
        file.fileName(), QStringLiteral("B1946AC92492D2347C6235B4D2611184")));
    QVERIFY(!post::isPostFile(file.fileName(), kMd5));
    QVERIFY(!post::isPostFile(file.fileName(), QString()));
    QVERIFY(
        !post::isPostFile(file.fileName() + QStringLiteral(".gone"),
                          QStringLiteral("b1946ac92492d2347c6235b4d2611184")));
  }
};

QTEST_MAIN(TestPostName)
#include "tst_postname.moc"

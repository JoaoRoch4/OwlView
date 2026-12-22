// SPDX-License-Identifier: BSD-3-Clause

#include <QFile>
#include <QSet>
#include <QTest>

#include "posttags.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
namespace {

QByteArray fixture(const char* name) {
  QFile file(QStringLiteral(TESTS_DATA_DIR "/posttags/") + QLatin1String(name));
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

owl::library::post::PostInfo infoOf(const char* name) {
  const std::optional<owl::library::post::PostInfo> info =
      owl::library::post::postInfoFromJson(
          fixture(name), QUrl(QStringLiteral("https://example.org/post")));
  return info ? *info : owl::library::post::PostInfo{};
}

bool has(const owl::library::post::PostInfo& info, const QString& ns,
         const QString& name) {
  return info.tags.contains(owl::library::post::PostTag{ns, name});
}

}  // namespace

class TestPostTags : public QObject {
  Q_OBJECT

 private slots:
  void safebooruTagsByNamespace() {
    const owl::library::post::PostInfo info = infoOf("safebooru.json");
    QCOMPARE(info.site, QStringLiteral("safebooru"));
    QCOMPARE(info.id, QStringLiteral("7345416"));
    QCOMPARE(info.md5, QStringLiteral("16f77525791b7b057678df877be4b246"));
    QCOMPARE(info.source,
             QUrl(QStringLiteral(
                 "https://x.com/gmmarady/status/2125098172741718066")));
    QCOMPARE(info.post, QUrl(QStringLiteral("https://example.org/post")));
    QVERIFY(has(info, QStringLiteral("creator"),
                QStringLiteral("dy.jpeg_(gmmarady)_(artist)")));
    QVERIFY(has(info, QStringLiteral("series"), QStringLiteral("original")));
    QVERIFY(has(info, QStringLiteral("meta"), QStringLiteral("absurdres")));
    QVERIFY(has(info, QString(), QStringLiteral("lighthouse")));
    QVERIFY(
        has(info, QStringLiteral("rating"), QStringLiteral("questionable")));
    QCOMPARE(info.creators(),
             QStringList{QStringLiteral("dy.jpeg_(gmmarady)_(artist)")});
  }

  // rule34's: no artist, the characters and the series typed, "sfw" a meta
  // tag, its rating a letter.
  void rule34TagsByNamespace() {
    const owl::library::post::PostInfo info = infoOf("rule34.json");
    QCOMPARE(info.site, QStringLiteral("rule34"));
    QCOMPARE(info.id, QStringLiteral("19445441"));
    QCOMPARE(info.md5, QStringLiteral("e1f777e9f979b6b26ee3513936a012b8"));
    QVERIFY(has(info, QStringLiteral("character"),
                QStringLiteral("air_shakur_(umamusume)")));
    QVERIFY(has(info, QStringLiteral("series"), QStringLiteral("umamusume")));
    QVERIFY(has(info, QStringLiteral("meta"), QStringLiteral("sfw")));
    QVERIFY(has(info, QString(), QStringLiteral("landscape")));
    QVERIFY(
        has(info, QStringLiteral("rating"), QStringLiteral("questionable")));
    QVERIFY(info.creators().isEmpty());
  }

  // gelbooru writes the id as a number and the rating as a word; its
  // "general" is the app's rating:safe.
  void gelbooruTagsByNamespace() {
    const owl::library::post::PostInfo info = infoOf("gelbooru.json");
    QCOMPARE(info.site, QStringLiteral("gelbooru"));
    QCOMPARE(info.id, QStringLiteral("15334848"));
    QVERIFY(has(info, QStringLiteral("creator"),
                QStringLiteral("rusuban_(yakumora_n)")));
    QVERIFY(
        has(info, QStringLiteral("character"), QStringLiteral("yakumo_ran")));
    QVERIFY(has(info, QStringLiteral("series"), QStringLiteral("touhou")));
    QVERIFY(has(info, QStringLiteral("meta"), QStringLiteral("highres")));
    QVERIFY(has(info, QString(), QStringLiteral("1girl")));
    QVERIFY(has(info, QStringLiteral("rating"), QStringLiteral("safe")));
  }

  // rule34's own tags list "skinny" twice; each tag comes once, though it
  // is in tags and in its tags_ list too.
  void noTagTwice() {
    const owl::library::post::PostInfo info = infoOf("rule34.json");
    QVERIFY(!info.tags.isEmpty());
    QSet<QString> seen;
    for (const owl::library::post::PostTag& tag : info.tags) {
      QVERIFY2(!seen.contains(tag.text()), qPrintable(tag.text()));
      seen.insert(tag.text());
    }
    QVERIFY(seen.contains(QStringLiteral("skinny")));
  }

  void colonInANameIsNotANamespace() {
    QCOMPARE(
        owl::library::post::postTagFromText(QStringLiteral("re:zero")),
        (owl::library::post::PostTag{QString(), QStringLiteral("re:zero")}));
    QCOMPARE(
        owl::library::post::postTagFromText(QStringLiteral("series:re:zero")),
        (owl::library::post::PostTag{QStringLiteral("series"),
                                     QStringLiteral("re:zero")}));
    QCOMPARE(
        owl::library::post::postTagFromText(QStringLiteral("creator:someone")),
        (owl::library::post::PostTag{QStringLiteral("creator"),
                                     QStringLiteral("someone")}));
    QCOMPARE((owl::library::post::PostTag{QStringLiteral("series"),
                                          QStringLiteral("re:zero")})
                 .text(),
             QStringLiteral("series:re:zero"));
    QCOMPARE((owl::library::post::PostTag{QString(), QStringLiteral("re:zero")})
                 .text(),
             QStringLiteral("re:zero"));
  }

  void boardTitles() {
    const std::optional<owl::library::post::BoardTitle> title =
        owl::library::post::boardTitle(QStringLiteral("rule34 1234567"));
    QVERIFY(title.has_value());
    QCOMPARE(title->site, QStringLiteral("rule34"));
    QCOMPARE(title->id, QStringLiteral("1234567"));
    QVERIFY(!owl::library::post::boardTitle(QStringLiteral("My video"))
                 .has_value());
    QVERIFY(!owl::library::post::boardTitle(QStringLiteral("rule34 abc"))
                 .has_value());
    QVERIFY(!owl::library::post::boardTitle(QString()).has_value());
  }

  void postUrls() {
    QCOMPARE(owl::library::post::postUrlFor(QStringLiteral("rule34"),
                                            QStringLiteral("42")),
             QUrl(QStringLiteral(
                 "https://rule34.xxx/index.php?page=post&s=view&id=42")));
    QCOMPARE(owl::library::post::postUrlFor(QStringLiteral("rule34.xxx"),
                                            QStringLiteral("42")),
             QUrl(QStringLiteral(
                 "https://rule34.xxx/index.php?page=post&s=view&id=42")));
    QCOMPARE(owl::library::post::postUrlFor(QStringLiteral("gelbooru.com"),
                                            QStringLiteral("7")),
             QUrl(QStringLiteral(
                 "https://gelbooru.com/index.php?page=post&s=view&id=7")));
  }

  // One post, one address (the user, 2026-12-22: "ainda está tendo vários
  // downloads repetidos"): the script sends the listing's link, which
  // carries the search (&tags=…), so the same post came under two pages.
  void aPostHasOneAddress() {
    using owl::library::post::canonicalPost;
    const QUrl plain(
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=42"));
    QCOMPARE(canonicalPost(QUrl(QStringLiteral(
                 "https://rule34.xxx/index.php?page=post&s=view&id=42&tags="
                 "blue_sky+cat"))),
             plain);
    QCOMPARE(canonicalPost(QUrl(QStringLiteral(
                 "https://rule34.xxx/index.php?id=42&page=post&s=view"))),
             plain);
    QCOMPARE(canonicalPost(plain), plain);
    // Another site's page, or one no post's: as it is.
    const QUrl other(QStringLiteral("https://x.test/post/42?tags=a"));
    QCOMPARE(canonicalPost(other), other);
    const QUrl listing(QStringLiteral(
        "https://rule34.xxx/index.php?page=post&s=list&tags=cat"));
    QCOMPARE(canonicalPost(listing), listing);
  }

  // The user's choice: one word for what is safe, whatever the board says.
  void safeIsSafe() {
    for (const char* rating : {"g", "s", "general", "safe"}) {
      const QByteArray json =
          QByteArray("{\"category\":\"x\",\"id\":\"1\",\"rating\":\"") +
          rating + "\"}";
      const std::optional<owl::library::post::PostInfo> info =
          owl::library::post::postInfoFromJson(json, QUrl());
      QVERIFY(info.has_value());
      QVERIFY2(info->tags.contains(owl::library::post::PostTag{
                   QStringLiteral("rating"), QStringLiteral("safe")}),
               rating);
    }
  }

  void brokenJson() {
    QVERIFY(!owl::library::post::postInfoFromJson("{", QUrl()).has_value());
    QVERIFY(!owl::library::post::postInfoFromJson("[]", QUrl()).has_value());
  }
};

QTEST_MAIN(TestPostTags)
#include "tst_posttags.moc"

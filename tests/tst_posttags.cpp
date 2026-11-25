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

PostInfo infoOf(const char* name) {
  const std::optional<PostInfo> info = postInfoFromJson(
      fixture(name), QUrl(QStringLiteral("https://example.org/post")));
  return info ? *info : PostInfo{};
}

bool has(const PostInfo& info, const QString& ns, const QString& name) {
  return info.tags.contains(PostTag{ns, name});
}

}  // namespace

class TestPostTags : public QObject {
  Q_OBJECT

 private slots:
  void safebooruTagsByNamespace() {
    const PostInfo info = infoOf("safebooru.json");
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
    const PostInfo info = infoOf("rule34.json");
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
    const PostInfo info = infoOf("gelbooru.json");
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
    const PostInfo info = infoOf("rule34.json");
    QVERIFY(!info.tags.isEmpty());
    QSet<QString> seen;
    for (const PostTag& tag : info.tags) {
      QVERIFY2(!seen.contains(tag.text()), qPrintable(tag.text()));
      seen.insert(tag.text());
    }
    QVERIFY(seen.contains(QStringLiteral("skinny")));
  }

  void colonInANameIsNotANamespace() {
    QCOMPARE(postTagFromText(QStringLiteral("re:zero")),
             (PostTag{QString(), QStringLiteral("re:zero")}));
    QCOMPARE(postTagFromText(QStringLiteral("series:re:zero")),
             (PostTag{QStringLiteral("series"), QStringLiteral("re:zero")}));
    QCOMPARE(postTagFromText(QStringLiteral("creator:someone")),
             (PostTag{QStringLiteral("creator"), QStringLiteral("someone")}));
    QCOMPARE(
        (PostTag{QStringLiteral("series"), QStringLiteral("re:zero")}).text(),
        QStringLiteral("series:re:zero"));
    QCOMPARE((PostTag{QString(), QStringLiteral("re:zero")}).text(),
             QStringLiteral("re:zero"));
  }

  void boardTitles() {
    const std::optional<BoardTitle> title =
        boardTitle(QStringLiteral("rule34 1234567"));
    QVERIFY(title.has_value());
    QCOMPARE(title->site, QStringLiteral("rule34"));
    QCOMPARE(title->id, QStringLiteral("1234567"));
    QVERIFY(!boardTitle(QStringLiteral("My video")).has_value());
    QVERIFY(!boardTitle(QStringLiteral("rule34 abc")).has_value());
    QVERIFY(!boardTitle(QString()).has_value());
  }

  void postUrls() {
    QCOMPARE(postUrlFor(QStringLiteral("rule34"), QStringLiteral("42")),
             QUrl(QStringLiteral(
                 "https://rule34.xxx/index.php?page=post&s=view&id=42")));
    QCOMPARE(postUrlFor(QStringLiteral("rule34.xxx"), QStringLiteral("42")),
             QUrl(QStringLiteral(
                 "https://rule34.xxx/index.php?page=post&s=view&id=42")));
    QCOMPARE(postUrlFor(QStringLiteral("gelbooru.com"), QStringLiteral("7")),
             QUrl(QStringLiteral(
                 "https://gelbooru.com/index.php?page=post&s=view&id=7")));
  }

  // The user's choice: one word for what is safe, whatever the board says.
  void safeIsSafe() {
    for (const char* rating : {"g", "s", "general", "safe"}) {
      const QByteArray json =
          QByteArray("{\"category\":\"x\",\"id\":\"1\",\"rating\":\"") +
          rating + "\"}";
      const std::optional<PostInfo> info = postInfoFromJson(json, QUrl());
      QVERIFY(info.has_value());
      QVERIFY2(info->tags.contains(
                   PostTag{QStringLiteral("rating"), QStringLiteral("safe")}),
               rating);
    }
  }

  void brokenJson() {
    QVERIFY(!postInfoFromJson("{", QUrl()).has_value());
    QVERIFY(!postInfoFromJson("[]", QUrl()).has_value());
  }
};

QTEST_MAIN(TestPostTags)
#include "tst_posttags.moc"

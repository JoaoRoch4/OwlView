// SPDX-License-Identifier: BSD-3-Clause

// owl::connection::gallery::tagapi: rule34's API for a post's tags with
// their types. The answer as the API gives it (its keys checked against the
// real one on 2026-12-10: the md5 is `hash`), the request's query, a refusal
// and an empty answer, and a lookup from a web server in the test.

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>
#include <QThread>
#include <QUrlQuery>
#include <memory>

#include "httpstub.h"
#include "posttags.h"
#include "tagapi.h"

namespace tagapi = owl::connection::gallery::tagapi;
using owl::library::post::PostTag;

namespace {

/** A tag of tag_info. */
QJsonObject tag(const char* name, const char* type) {
  return {{QStringLiteral("tag"), QLatin1String(name)},
          {QStringLiteral("count"), 12},
          {QStringLiteral("type"), QLatin1String(type)}};
}

/** The API's answer for one post, as it writes it (more keys, ignored). */
QByteArray answer() {
  const QJsonObject post{
      {QStringLiteral("id"), 11641305},
      {QStringLiteral("hash"),
       QStringLiteral("e431232a1ac65c22ef3c7da9fa9cdb15")},
      {QStringLiteral("rating"), QStringLiteral("explicit")},
      {QStringLiteral("source"), QStringLiteral("https://x.com/a/status/1")},
      {QStringLiteral("score"), 40},
      {QStringLiteral("sample"), true},
      {QStringLiteral("tags"), QStringLiteral("rouge_the_bat solo")},
      {QStringLiteral("tag_info"),
       QJsonArray{tag("some_artist", "artist"),
                  tag("rouge_the_bat", "character"),
                  tag("sonic_the_hedgehog_(series)", "copyright"),
                  tag("animated", "metadata"), tag("solo", "tag")}}};
  return QJsonDocument(QJsonArray{post}).toJson(QJsonDocument::Compact);
}

owl::connection::gallery::BoardLogin login() {
  owl::connection::gallery::BoardLogin login;
  login.apiKey = QStringLiteral("0123456789abcdef0123456789abcdef");
  login.userId = QStringLiteral("42");
  return login;
}

bool has(const QList<PostTag>& tags, const char* ns, const char* name) {
  return tags.contains(PostTag{QLatin1String(ns), QLatin1String(name)});
}

}  // namespace

class TestTagApi : public QObject {
  Q_OBJECT

 private slots:
  // Each type to its namespace, as gallery-dl's lists would give it; the
  // post's page, md5 and source.
  void anAnswerIsThePost() {
    const std::optional<owl::library::post::PostInfo> post =
        tagapi::postFromAnswer(answer());
    QVERIFY(post.has_value());
    QCOMPARE(post->site, QStringLiteral("rule34"));
    QCOMPARE(post->id, QStringLiteral("11641305"));
    QCOMPARE(post->md5, QStringLiteral("e431232a1ac65c22ef3c7da9fa9cdb15"));
    QCOMPARE(post->post,
             QUrl(QStringLiteral(
                 "https://rule34.xxx/index.php?page=post&s=view&id=11641305")));
    QVERIFY(has(post->tags, "creator", "some_artist"));
    QVERIFY(has(post->tags, "character", "rouge_the_bat"));
    QVERIFY(has(post->tags, "series", "sonic_the_hedgehog_(series)"));
    QVERIFY(has(post->tags, "meta", "animated"));
    QVERIFY(has(post->tags, "", "solo"));
  }

  // The API's refusal (text), an empty list, nothing: no post.
  void noPostIsNone() {
    QVERIFY(!tagapi::postFromAnswer("Missing authentication.").has_value());
    QVERIFY(!tagapi::postFromAnswer("[]").has_value());
    QVERIFY(!tagapi::postFromAnswer(QByteArray()).has_value());
  }

  // By id, or by the file's md5; nothing without a key.
  void theRequestNamesThePost() {
    const QUrlQuery byId(tagapi::requestUrl(QStringLiteral("7"), {}, login()));
    QCOMPARE(byId.queryItemValue(QStringLiteral("id")), QStringLiteral("7"));
    QCOMPARE(byId.queryItemValue(QStringLiteral("fields")),
             QStringLiteral("tag_info"));
    QCOMPARE(byId.queryItemValue(QStringLiteral("user_id")),
             QStringLiteral("42"));
    const QUrlQuery byMd5(
        tagapi::requestUrl({}, QStringLiteral("abc"), login()));
    QCOMPARE(byMd5.queryItemValue(QStringLiteral("tags")),
             QStringLiteral("md5:abc"));
    QVERIFY(tagapi::requestUrl(QStringLiteral("7"), {}, {}).isEmpty());
    QVERIFY(tagapi::requestUrl({}, {}, login()).isEmpty());
  }

  // From a web server: the request reaches it, the post comes back.
  void looksUpFromTheServer() {
    HttpStub stub;
    stub.serve(QStringLiteral("/index.php"), answer());
    tagapi::setApiUrl(stub.url(QStringLiteral("/index.php")));
    tagapi::Lookup found;
    // The lookup blocks; the stub answers from this thread's events.
    std::unique_ptr<QThread> worker(QThread::create([&found] {
      found = tagapi::lookUp(QStringLiteral("11641305"), {}, login());
    }));
    worker->start();
    QTRY_VERIFY_WITH_TIMEOUT(worker->isFinished(), 20000);
    tagapi::setApiUrl({});
    QVERIFY2(found.error.isEmpty(), qPrintable(found.error));
    QVERIFY(found.post.has_value());
    QVERIFY(has(found.post->tags, "character", "rouge_the_bat"));
    QCOMPARE(stub.targets().size(), 1);
    QVERIFY(stub.targets().front().contains(QStringLiteral("id=11641305")));
  }
};

QTEST_GUILESS_MAIN(TestTagApi)
#include "tst_tagapi.moc"

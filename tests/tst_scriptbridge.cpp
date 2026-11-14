// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QTest>
#include <QUrl>
#include <optional>

#include "bridgeprotocol.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

constexpr char kToken[] = "s3cr3t-token_ABC";

// The managers' stand-in: what was asked of it, and what it answers.
class FakeBackend : public bridge::Backend {
 public:
  QString version() const override { return QStringLiteral("1.2.3"); }
  int queueDownload(const bridge::DownloadOrder& order) override {
    orders.append(order);
    return next_id;
  }
  std::optional<bridge::DownloadState> downloadState(int id) const override {
    if (!states.contains(id)) return std::nullopt;
    return states.value(id);
  }

  QList<bridge::DownloadOrder> orders;
  int next_id = 7;
  QHash<int, bridge::DownloadState> states;
};

QByteArray auth() { return QByteArray("Bearer ") + kToken; }

bridge::Request request(const QByteArray& method, const QByteArray& path,
                        const QByteArray& body = {},
                        const QByteArray& authorization = auth()) {
  bridge::Request request;
  request.method = method;
  request.path = path;
  request.authorization = authorization;
  request.body = body;
  return request;
}

QJsonObject json(const bridge::Reply& reply) {
  return QJsonDocument::fromJson(reply.body).object();
}

// The raw request, as curl or Firefox send it.
QByteArray wire(const QByteArray& head, const QByteArray& body = {}) {
  QByteArray bytes = head;
  if (!body.isEmpty()) {
    bytes += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
  }
  return bytes + "\r\n" + body;
}

}  // namespace

class TestScriptBridge : public QObject {
  Q_OBJECT

 private slots:
  // ── The parser ──

  void parsesAWholeRequest() {
    bridge::RequestParser parser;
    const auto state = parser.feed(
        wire("POST /v1/download HTTP/1.1\r\nHost: 127.0.0.1:8745\r\n"
             "Authorization: Bearer abc\r\nContent-Type: application/json\r\n",
             "{\"url\":\"https://x/y.mp4\"}"));
    QCOMPARE(state, bridge::RequestParser::State::kComplete);
    QCOMPARE(parser.request().method, QByteArray("POST"));
    QCOMPARE(parser.request().path, QByteArray("/v1/download"));
    QCOMPARE(parser.request().authorization, QByteArray("Bearer abc"));
    QCOMPARE(parser.request().body,
             QByteArray("{\"url\":\"https://x/y.mp4\"}"));
  }

  // TCP hands the request over in pieces of any size, down to one byte.
  void parsesARequestArrivingByteByByte() {
    const QByteArray bytes =
        wire("POST /v1/download HTTP/1.1\r\nAuthorization: Bearer abc\r\n",
             "{\"reduce\":true}");
    bridge::RequestParser parser;
    for (qsizetype i = 0; i < bytes.size() - 1; ++i) {
      QCOMPARE(parser.feed(bytes.mid(i, 1)),
               bridge::RequestParser::State::kIncomplete);
    }
    QCOMPARE(parser.feed(bytes.right(1)),
             bridge::RequestParser::State::kComplete);
    QCOMPARE(parser.request().body, QByteArray("{\"reduce\":true}"));
  }

  void waitsForTheWholeBody() {
    bridge::RequestParser parser;
    QCOMPARE(parser.feed("POST /v1/download HTTP/1.1\r\nContent-Length: "
                         "10\r\n\r\n12345"),
             bridge::RequestParser::State::kIncomplete);
    QCOMPARE(parser.feed("67890extra"),
             bridge::RequestParser::State::kComplete);
    QCOMPARE(parser.request().body, QByteArray("1234567890"));
  }

  void headerNamesAndValuesAreLoose() {
    bridge::RequestParser parser;
    QCOMPARE(parser.feed("GET /v1/status HTTP/1.0\r\nAUTHORIZATION:   Bearer "
                         "abc  \r\ncontent-length: 0\r\n\r\n"),
             bridge::RequestParser::State::kComplete);
    QCOMPARE(parser.request().authorization, QByteArray("Bearer abc"));
  }

  void acceptsBareLineFeeds() {
    bridge::RequestParser parser;
    QCOMPARE(parser.feed("GET /v1/status HTTP/1.1\nAuthorization: x\n\n"),
             bridge::RequestParser::State::kComplete);
    QCOMPARE(parser.request().authorization, QByteArray("x"));
  }

  // The query never reaches the router: no token in the URL.
  void dropsTheQuery() {
    bridge::RequestParser parser;
    parser.feed("GET /v1/status?token=abc HTTP/1.1\r\n\r\n");
    QCOMPARE(parser.request().path, QByteArray("/v1/status"));
  }

  void refusesABadRequestLine_data() {
    QTest::addColumn<QByteArray>("head");
    QTest::newRow("garbage") << QByteArray("GARBAGE\r\n\r\n");
    QTest::newRow("no slash") << QByteArray("GET v1/status HTTP/1.1\r\n\r\n");
    QTest::newRow("absolute")
        << QByteArray("GET http://127.0.0.1:8745/v1/status HTTP/1.1\r\n\r\n");
    QTest::newRow("http/2") << QByteArray("GET / HTTP/2.0\r\n\r\n");
    QTest::newRow("two spaces") << QByteArray("GET  / HTTP/1.1\r\n\r\n");
    QTest::newRow("no colon") << QByteArray("GET / HTTP/1.1\r\nHost\r\n\r\n");
    QTest::newRow("space before colon")
        << QByteArray("GET / HTTP/1.1\r\nHost : x\r\n\r\n");
    QTest::newRow("folded")
        << QByteArray("GET / HTTP/1.1\r\nA: b\r\n c\r\n\r\n");
  }
  void refusesABadRequestLine() {
    QFETCH(QByteArray, head);
    bridge::RequestParser parser;
    QCOMPARE(parser.feed(head), bridge::RequestParser::State::kBad);
    QCOMPARE(bridge::refusal(parser).status, 400);
    QVERIFY(!parser.error().isEmpty());
  }

  void refusesABadContentLength_data() {
    QTest::addColumn<QByteArray>("headers");
    QTest::newRow("letters") << QByteArray("Content-Length: ten\r\n");
    QTest::newRow("negative") << QByteArray("Content-Length: -1\r\n");
    QTest::newRow("empty") << QByteArray("Content-Length: \r\n");
    QTest::newRow("conflicting")
        << QByteArray("Content-Length: 2\r\nContent-Length: 3\r\n");
    QTest::newRow("chunked") << QByteArray("Transfer-Encoding: chunked\r\n");
  }
  void refusesABadContentLength() {
    QFETCH(QByteArray, headers);
    bridge::RequestParser parser;
    QCOMPARE(parser.feed("POST /v1/download HTTP/1.1\r\n" + headers + "\r\n"),
             bridge::RequestParser::State::kBad);
  }

  void sameContentLengthTwiceIsFine() {
    bridge::RequestParser parser;
    QCOMPARE(parser.feed("POST /v1/download HTTP/1.1\r\nContent-Length: "
                         "2\r\nContent-Length: 2\r\n\r\nab"),
             bridge::RequestParser::State::kComplete);
  }

  // Refused from the header, before any of the body is kept.
  void refusesABodyPastTheCap() {
    bridge::RequestParser parser;
    const QByteArray head = "POST /v1/download HTTP/1.1\r\nContent-Length: " +
                            QByteArray::number(bridge::kMaxBody + 1) +
                            "\r\n\r\n";
    QCOMPARE(parser.feed(head), bridge::RequestParser::State::kTooLarge);
    QCOMPARE(bridge::refusal(parser).status, 413);
    // Further bytes change nothing.
    QCOMPARE(parser.feed("x"), bridge::RequestParser::State::kTooLarge);
  }

  void takesABodyAtTheCap() {
    bridge::RequestParser parser;
    const QByteArray body(bridge::kMaxBody, 'a');
    QCOMPARE(parser.feed(wire("POST /v1/download HTTP/1.1\r\n", body)),
             bridge::RequestParser::State::kComplete);
    QCOMPARE(parser.request().body.size(), bridge::kMaxBody);
  }

  void refusesEndlessHeaders() {
    bridge::RequestParser parser;
    QByteArray bytes = "GET /v1/status HTTP/1.1\r\n";
    while (bytes.size() <= bridge::kMaxHead) bytes += "X-Filler: abcdef\r\n";
    QCOMPARE(parser.feed(bytes), bridge::RequestParser::State::kTooLarge);
    QCOMPARE(bridge::refusal(parser).status, 413);
  }

  // ── The token ──

  void sameSecretComparesWholeValues() {
    QVERIFY(bridge::sameSecret("abc", "abc"));
    QVERIFY(!bridge::sameSecret("abc", "abd"));
    QVERIFY(!bridge::sameSecret("abc", "abcd"));
    QVERIFY(!bridge::sameSecret("abcd", "abc"));
    QVERIFY(!bridge::sameSecret("", "abc"));
  }

  void refusesAMissingOrWrongToken_data() {
    QTest::addColumn<QByteArray>("authorization");
    QTest::newRow("missing") << QByteArray();
    QTest::newRow("wrong") << QByteArray("Bearer nope");
    QTest::newRow("prefix") << QByteArray("Bearer s3cr3t");
    QTest::newRow("longer") << (auth() + "x");
    QTest::newRow("no scheme") << QByteArray(kToken);
    QTest::newRow("basic") << (QByteArray("Basic ") + kToken);
    QTest::newRow("bearer alone") << QByteArray("Bearer");
  }
  void refusesAMissingOrWrongToken() {
    QFETCH(QByteArray, authorization);
    FakeBackend backend;
    const bridge::Reply reply = bridge::route(
        request("GET", "/v1/status", {}, authorization), kToken, &backend);
    QCOMPARE(reply.status, 401);
    QCOMPARE(json(reply).value("ok").toBool(true), false);
    QVERIFY(!json(reply).value("error").toString().isEmpty());
    // Nothing reaches the managers.
    const bridge::Reply post =
        bridge::route(request("POST", "/v1/download",
                              "{\"url\":\"https://x/y.mp4\",\"reduce\":false}",
                              authorization),
                      kToken, &backend);
    QCOMPARE(post.status, 401);
    QVERIFY(backend.orders.isEmpty());
  }

  void takesTheRightTokenInAnyCase() {
    FakeBackend backend;
    QCOMPARE(
        bridge::route(request("GET", "/v1/status"), kToken, &backend).status,
        200);
    QCOMPARE(bridge::route(request("GET", "/v1/status", {},
                                   QByteArray("bearer   ") + kToken),
                           kToken, &backend)
                 .status,
             200);
  }

  // No token set yet: nothing gets in, not even an empty one.
  void anEmptyTokenLetsNothingIn() {
    FakeBackend backend;
    QCOMPARE(
        bridge::route(request("GET", "/v1/status", {}, "Bearer "), "", &backend)
            .status,
        401);
    QCOMPARE(bridge::route(request("GET", "/v1/status", {}, ""), "", &backend)
                 .status,
             401);
  }

  // ── Routes ──

  void statusSaysWhoAnswers() {
    FakeBackend backend;
    const bridge::Reply reply =
        bridge::route(request("GET", "/v1/status"), kToken, &backend);
    QCOMPARE(reply.status, 200);
    const QJsonObject body = json(reply);
    QCOMPARE(body.value("ok").toBool(), true);
    QCOMPARE(body.value("app").toString(), QStringLiteral("QtMediaPlayer"));
    QCOMPARE(body.value("version").toString(), QStringLiteral("1.2.3"));
    QCOMPARE(body.value("api").toInt(), 1);
  }

  // A browser's preflight carries no token: refused as a method all the same.
  void refusesOtherMethodsBeforeTheToken_data() {
    QTest::addColumn<QByteArray>("method");
    QTest::newRow("OPTIONS") << QByteArray("OPTIONS");
    QTest::newRow("PUT") << QByteArray("PUT");
    QTest::newRow("DELETE") << QByteArray("DELETE");
    QTest::newRow("HEAD") << QByteArray("HEAD");
    QTest::newRow("get") << QByteArray("get");
  }
  void refusesOtherMethodsBeforeTheToken() {
    QFETCH(QByteArray, method);
    FakeBackend backend;
    for (const QByteArray& authorization : {QByteArray(), auth()}) {
      const bridge::Reply reply = bridge::route(
          request(method, "/v1/download", {}, authorization), kToken, &backend);
      QCOMPARE(reply.status, 405);
      QCOMPARE(json(reply).value("ok").toBool(true), false);
      QVERIFY(bridge::toHttp(reply).contains("\r\nAllow: GET, POST\r\n"));
    }
  }

  void wrongMethodOnARoute_data() {
    QTest::addColumn<QByteArray>("method");
    QTest::addColumn<QByteArray>("path");
    QTest::addColumn<QByteArray>("allow");
    QTest::newRow("POST status")
        << QByteArray("POST") << QByteArray("/v1/status") << QByteArray("GET");
    QTest::newRow("GET download")
        << QByteArray("GET") << QByteArray("/v1/download")
        << QByteArray("POST");
    QTest::newRow("POST state")
        << QByteArray("POST") << QByteArray("/v1/download/7")
        << QByteArray("GET");
  }
  void wrongMethodOnARoute() {
    QFETCH(QByteArray, method);
    QFETCH(QByteArray, path);
    QFETCH(QByteArray, allow);
    FakeBackend backend;
    backend.states.insert(7, {});
    const bridge::Reply reply =
        bridge::route(request(method, path), kToken, &backend);
    QCOMPARE(reply.status, 405);
    QVERIFY(bridge::toHttp(reply).contains("\r\nAllow: " + allow + "\r\n"));
    QVERIFY(backend.orders.isEmpty());
  }

  void unknownRoutesAre404_data() {
    QTest::addColumn<QByteArray>("path");
    QTest::newRow("root") << QByteArray("/");
    QTest::newRow("other") << QByteArray("/v1/other");
    QTest::newRow("trailing slash") << QByteArray("/v1/status/");
    QTest::newRow("v2") << QByteArray("/v2/status");
    QTest::newRow("no id") << QByteArray("/v1/download/");
    QTest::newRow("letters") << QByteArray("/v1/download/abc");
    QTest::newRow("negative") << QByteArray("/v1/download/-7");
    QTest::newRow("zero") << QByteArray("/v1/download/0");
    QTest::newRow("huge") << QByteArray("/v1/download/99999999999999999999");
    QTest::newRow("unknown id") << QByteArray("/v1/download/8");
    QTest::newRow("deeper") << QByteArray("/v1/download/7/x");
  }
  void unknownRoutesAre404() {
    QFETCH(QByteArray, path);
    FakeBackend backend;
    backend.states.insert(7, {});
    const bridge::Reply reply =
        bridge::route(request("GET", path), kToken, &backend);
    QCOMPARE(reply.status, 404);
    QCOMPARE(json(reply).value("ok").toBool(true), false);
    QVERIFY(!json(reply).value("error").toString().isEmpty());
  }

  void queuesADownload() {
    FakeBackend backend;
    const bridge::Reply reply = bridge::route(
        request("POST", "/v1/download",
                "{\"url\":\"https://api-cdn-mp4.rule34.xxx/images/1/"
                "a.mp4\",\"referer\":\"https://rule34.xxx/\",\"title\":"
                "\"rule34   1234567\",\"reduce\":true}"),
        kToken, &backend);
    QCOMPARE(reply.status, 202);
    QCOMPARE(json(reply).value("ok").toBool(), true);
    QCOMPARE(json(reply).value("id").toInt(), 7);
    QCOMPARE(backend.orders.size(), 1);
    const bridge::DownloadOrder& order = backend.orders.first();
    QCOMPARE(order.url, QUrl("https://api-cdn-mp4.rule34.xxx/images/1/a.mp4"));
    QCOMPARE(order.referer, QUrl("https://rule34.xxx/"));
    QCOMPARE(order.title, QStringLiteral("rule34 1234567"));
    QVERIFY(order.reduce);
  }

  // referer and title may be left out; reduce false by default.
  void optionalFieldsMayBeMissing() {
    FakeBackend backend;
    const bridge::Reply reply = bridge::route(
        request("POST", "/v1/download", "{\"url\":\"http://x/y.webm\"}"),
        kToken, &backend);
    QCOMPARE(reply.status, 202);
    QCOMPARE(backend.orders.size(), 1);
    QVERIFY(backend.orders.first().referer.isEmpty());
    QVERIFY(backend.orders.first().title.isEmpty());
    QVERIFY(!backend.orders.first().reduce);
    // Null as missing.
    QCOMPARE(bridge::route(request("POST", "/v1/download",
                                   "{\"url\":\"http://x/y.webm\",\"referer\":"
                                   "null,\"title\":null,\"reduce\":false}"),
                           kToken, &backend)
                 .status,
             202);
  }

  void refusesABadDownload_data() {
    QTest::addColumn<QByteArray>("body");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("not JSON") << QByteArray("url=https://x/y.mp4");
    QTest::newRow("array") << QByteArray("[]");
    QTest::newRow("no url") << QByteArray("{\"reduce\":false}");
    QTest::newRow("empty url") << QByteArray("{\"url\":\"\",\"reduce\":false}");
    QTest::newRow("ftp") << QByteArray(
        "{\"url\":\"ftp://x/y.mp4\",\"reduce\":false}");
    QTest::newRow("javascript")
        << QByteArray("{\"url\":\"javascript:alert(1)\",\"reduce\":false}");
    QTest::newRow("file") << QByteArray(
        "{\"url\":\"file:///sdcard/x.mp4\",\"reduce\":false}");
    QTest::newRow("no host")
        << QByteArray("{\"url\":\"https:///y.mp4\",\"reduce\":false}");
    QTest::newRow("bad referer") << QByteArray(
        "{\"url\":\"https://x/y.mp4\",\"referer\":\"site\",\"reduce\":false}");
    QTest::newRow("reduce as text")
        << QByteArray("{\"url\":\"https://x/y.mp4\",\"reduce\":\"yes\"}");
    QTest::newRow("url as number") << QByteArray("{\"url\":5}");
  }
  void refusesABadDownload() {
    QFETCH(QByteArray, body);
    FakeBackend backend;
    const bridge::Reply reply =
        bridge::route(request("POST", "/v1/download", body), kToken, &backend);
    QCOMPARE(reply.status, 400);
    QCOMPARE(json(reply).value("ok").toBool(true), false);
    QVERIFY(!json(reply).value("error").toString().isEmpty());
    QVERIFY(backend.orders.isEmpty());
  }

  void aRefusedQueueIs500() {
    FakeBackend backend;
    backend.next_id = 0;
    QCOMPARE(bridge::route(request("POST", "/v1/download",
                                   "{\"url\":\"https://x/y.mp4\"}"),
                           kToken, &backend)
                 .status,
             500);
  }

  void noBackendIs500() {
    QCOMPARE(
        bridge::route(request("GET", "/v1/status"), kToken, nullptr).status,
        500);
    // The token still comes first.
    QCOMPARE(
        bridge::route(request("GET", "/v1/status", {}, ""), kToken, nullptr)
            .status,
        401);
  }

  // Under way: no file, error nor reduce in the reply.
  void stateOfADownloadUnderWay() {
    FakeBackend backend;
    bridge::DownloadState state;
    state.status = bridge::JobStatus::kRunning;
    state.progress = 0.25;
    backend.states.insert(7, state);
    const bridge::Reply reply =
        bridge::route(request("GET", "/v1/download/7"), kToken, &backend);
    QCOMPARE(reply.status, 200);
    const QJsonObject body = json(reply);
    QCOMPARE(body.value("ok").toBool(), true);
    QCOMPARE(body.value("id").toInt(), 7);
    QCOMPARE(body.value("status").toString(), QStringLiteral("running"));
    QCOMPARE(body.value("progress").toDouble(), 0.25);
    QVERIFY(!body.contains("file"));
    QVERIFY(!body.contains("error"));
    QVERIFY(!body.contains("reduce"));
  }

  void stateOfADoneDownloadWithItsConversion() {
    FakeBackend backend;
    bridge::DownloadState state;
    state.status = bridge::JobStatus::kDone;
    state.progress = 1;
    state.file = QStringLiteral("/storage/emulated/0/Download/a [a].mp4");
    state.conversion =
        bridge::Conversion{bridge::ConversionStatus::kRunning, 0.5};
    backend.states.insert(7, state);
    const QJsonObject body =
        json(bridge::route(request("GET", "/v1/download/7"), kToken, &backend));
    QCOMPARE(body.value("status").toString(), QStringLiteral("done"));
    QCOMPARE(body.value("progress").toDouble(), 1.0);
    QCOMPARE(body.value("file").toString(), state.file);
    const QJsonObject reduce = body.value("reduce").toObject();
    QCOMPARE(reduce.value("status").toString(), QStringLiteral("running"));
    QCOMPARE(reduce.value("progress").toDouble(), 0.5);
  }

  void stateOfAFailedDownload() {
    FakeBackend backend;
    bridge::DownloadState state;
    state.status = bridge::JobStatus::kFailed;
    state.error = QStringLiteral("HTTP Error 403: Forbidden");
    backend.states.insert(3, state);
    const QJsonObject body =
        json(bridge::route(request("GET", "/v1/download/3"), kToken, &backend));
    QCOMPARE(body.value("status").toString(), QStringLiteral("failed"));
    QCOMPARE(body.value("progress").toDouble(), -1.0);
    QCOMPARE(body.value("error").toString(), state.error);
  }

  void everyStatusHasItsName_data() {
    QTest::addColumn<int>("job");
    QTest::addColumn<QString>("name");
    QTest::newRow("queued")
        << static_cast<int>(bridge::JobStatus::kQueued) << "queued";
    QTest::newRow("running")
        << static_cast<int>(bridge::JobStatus::kRunning) << "running";
    QTest::newRow("done") << static_cast<int>(bridge::JobStatus::kDone)
                          << "done";
    QTest::newRow("failed")
        << static_cast<int>(bridge::JobStatus::kFailed) << "failed";
    QTest::newRow("cancelled")
        << static_cast<int>(bridge::JobStatus::kCancelled) << "cancelled";
  }
  void everyStatusHasItsName() {
    QFETCH(int, job);
    QFETCH(QString, name);
    FakeBackend backend;
    bridge::DownloadState state;
    state.status = static_cast<bridge::JobStatus>(job);
    backend.states.insert(1, state);
    QCOMPARE(
        json(bridge::route(request("GET", "/v1/download/1"), kToken, &backend))
            .value("status")
            .toString(),
        name);
  }

  void everyConversionHasItsName_data() {
    QTest::addColumn<int>("conversion");
    QTest::addColumn<QString>("name");
    using C = bridge::ConversionStatus;
    QTest::newRow("waiting") << static_cast<int>(C::kWaiting) << "waiting";
    QTest::newRow("fits") << static_cast<int>(C::kFits) << "fits";
    QTest::newRow("queued") << static_cast<int>(C::kQueued) << "queued";
    QTest::newRow("running") << static_cast<int>(C::kRunning) << "running";
    QTest::newRow("done") << static_cast<int>(C::kDone) << "done";
    QTest::newRow("failed") << static_cast<int>(C::kFailed) << "failed";
    QTest::newRow("cancelled")
        << static_cast<int>(C::kCancelled) << "cancelled";
  }
  void everyConversionHasItsName() {
    QFETCH(int, conversion);
    QFETCH(QString, name);
    FakeBackend backend;
    bridge::DownloadState state;
    state.status = bridge::JobStatus::kDone;
    state.conversion =
        bridge::Conversion{static_cast<bridge::ConversionStatus>(conversion)};
    backend.states.insert(1, state);
    const QJsonObject reduce =
        json(bridge::route(request("GET", "/v1/download/1"), kToken, &backend))
            .value("reduce")
            .toObject();
    QCOMPARE(reduce.value("status").toString(), name);
    QCOMPARE(reduce.value("progress").toDouble(), -1.0);
  }

  // ── The bytes sent back ──

  void repliesAreJsonAndClose() {
    FakeBackend backend;
    const QByteArray http = bridge::toHttp(bridge::route(
        request("POST", "/v1/download", "{\"url\":\"https://x/y.mp4\"}"),
        kToken, &backend));
    QVERIFY(http.startsWith("HTTP/1.1 202 Accepted\r\n"));
    QVERIFY(http.contains("\r\nContent-Type: application/json\r\n"));
    QVERIFY(http.contains("\r\nConnection: close\r\n"));
    const qsizetype split = http.indexOf("\r\n\r\n");
    QVERIFY(split > 0);
    const QByteArray body = http.mid(split + 4);
    QVERIFY(http.contains(
        "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n"));
    QCOMPARE(QJsonDocument::fromJson(body).object().value("id").toInt(), 7);
  }

  void a401AsksForTheBearer() {
    FakeBackend backend;
    const QByteArray http = bridge::toHttp(
        bridge::route(request("GET", "/v1/status", {}, ""), kToken, &backend));
    QVERIFY(http.startsWith("HTTP/1.1 401 Unauthorized\r\n"));
    QVERIFY(http.contains("\r\nWWW-Authenticate: Bearer\r\n"));
  }

  // A page may send to 127.0.0.1, but never reads a reply: no CORS header
  // in any of them.
  void noReplyHasCorsHeaders() {
    FakeBackend backend;
    backend.states.insert(7, {});
    QList<bridge::Reply> replies{
        bridge::route(request("GET", "/v1/status"), kToken, &backend),
        bridge::route(request("GET", "/v1/status", {}, ""), kToken, &backend),
        bridge::route(request("OPTIONS", "/v1/download", {}, ""), kToken,
                      &backend),
        bridge::route(
            request("POST", "/v1/download", "{\"url\":\"https://x/y.mp4\"}"),
            kToken, &backend),
        bridge::route(request("POST", "/v1/download", "{"), kToken, &backend),
        bridge::route(request("GET", "/v1/download/7"), kToken, &backend),
        bridge::route(request("GET", "/v1/download/9"), kToken, &backend),
        bridge::route(request("GET", "/v1/status"), kToken, nullptr)};
    bridge::RequestParser bad;
    bad.feed("NONSENSE\r\n\r\n");
    replies.append(bridge::refusal(bad));
    bridge::RequestParser large;
    large.feed("POST / HTTP/1.1\r\nContent-Length: 999999999\r\n\r\n");
    replies.append(bridge::refusal(large));
    for (const bridge::Reply& reply : replies) {
      const QByteArray http = bridge::toHttp(reply).toLower();
      QVERIFY2(!http.contains("access-control-"), http.constData());
      // Every reply is JSON with ok.
      QVERIFY2(json(reply).contains("ok"), reply.body.constData());
    }
  }
};

QTEST_GUILESS_MAIN(TestScriptBridge)
#include "tst_scriptbridge.moc"

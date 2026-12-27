// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QTest>

#include "owl/external/qt/agent/http.h"

using owl::external::qt::agent::head;
using owl::external::qt::agent::jsonReply;
using owl::external::qt::agent::Parser;
using owl::external::qt::agent::ParseState;

// owl::qt-agent's HTTP framing (owl-stl, src/external/qt/agent/http.cpp):
// the rules of the OwlView's TypeScript parser (src/ts/bridge.mts), ported.
// The library is tested here, in the OwlView's cloud, as owl-stl has no
// tests of its own (owl-stl's
// docs/superpowers/plans/2026-12-27-owl-agent.md, Task 2).
class TestAgentHttp : public QObject {
  Q_OBJECT

 private slots:
  void aWholeGet() {
    Parser parser;
    QCOMPARE(parser.feed("GET /debug/state?since=3 HTTP/1.1\r\n"
                         "Authorization: Bearer abc\r\n\r\n"),
             ParseState::kComplete);
    QCOMPARE(parser.request().method, QByteArray("GET"));
    QCOMPARE(parser.request().path, QByteArray("/debug/state"));
    QCOMPARE(parser.request().query, QByteArray("since=3"));
    QCOMPARE(parser.request().authorization, QByteArray("Bearer abc"));
    QVERIFY(parser.request().body.isEmpty());
  }

  // A socket gives the bytes as they come.
  void bytesInPieces() {
    const QByteArray request("GET /debug/tree HTTP/1.1\r\nHost: x\r\n\r\n");
    Parser parser;
    for (qsizetype at = 0; at + 1 < request.size(); ++at) {
      QCOMPARE(parser.feed(request.sliced(at, 1)), ParseState::kIncomplete);
    }
    QCOMPARE(parser.feed(request.sliced(request.size() - 1)),
             ParseState::kComplete);
    QCOMPARE(parser.request().path, QByteArray("/debug/tree"));
  }

  void aBodyByContentLength() {
    Parser whole;
    QCOMPARE(whole.feed("POST /debug/tap HTTP/1.1\r\nContent-Length: 5\r\n"
                        "\r\nhello"),
             ParseState::kComplete);
    QCOMPARE(whole.request().body, QByteArray("hello"));

    Parser short_one;
    QCOMPARE(short_one.feed("POST /debug/tap HTTP/1.1\r\nContent-Length: 5\r\n"
                            "\r\nhell"),
             ParseState::kIncomplete);
    QCOMPARE(short_one.feed("o"), ParseState::kComplete);
    QCOMPARE(short_one.request().body, QByteArray("hello"));
  }

  void lfOnlyHeads() {
    Parser parser;
    QCOMPARE(parser.feed("GET / HTTP/1.0\n\n"), ParseState::kComplete);
    QCOMPARE(parser.request().path, QByteArray("/"));
  }

  void aHeadOverTheCap() {
    Parser parser;
    QByteArray head_bytes("GET / HTTP/1.1\r\nX: ");
    head_bytes.append(QByteArray(8193 - head_bytes.size(), 'a'));
    QCOMPARE(parser.feed(head_bytes), ParseState::kTooLarge);
    QVERIFY(!parser.error().isEmpty());
  }

  void aBodyOverTheCap() {
    Parser over;
    QCOMPARE(over.feed("POST / HTTP/1.1\r\nContent-Length: 65537\r\n\r\n"),
             ParseState::kTooLarge);
    Parser huge;
    QCOMPARE(
        huge.feed("POST / HTTP/1.1\r\nContent-Length: 1234567890123\r\n\r\n"),
        ParseState::kTooLarge);
    Parser at_the_cap;
    QCOMPARE(
        at_the_cap.feed("POST / HTTP/1.1\r\nContent-Length: 65536\r\n\r\n"),
        ParseState::kIncomplete);
  }

  void badOnes_data() {
    QTest::addColumn<QByteArray>("request");
    QTest::newRow("four parts") << QByteArray("G T / HTTP/1.1\r\n\r\n");
    QTest::newRow("method not a token") << QByteArray("G(T / HTTP/1.1\r\n\r\n");
    QTest::newRow("no slash") << QByteArray("GET debug HTTP/1.1\r\n\r\n");
    QTest::newRow("HTTP/2") << QByteArray("GET / HTTP/2\r\n\r\n");
    QTest::newRow("no colon") << QByteArray("GET / HTTP/1.1\r\nHost x\r\n\r\n");
    QTest::newRow("folded")
        << QByteArray("GET / HTTP/1.1\r\nHost: x\r\n y\r\n\r\n");
    QTest::newRow("chunked")
        << QByteArray("POST / HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n");
    QTest::newRow("two lengths") << QByteArray(
        "POST / HTTP/1.1\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\n");
    QTest::newRow("two authorizations") << QByteArray(
        "GET / HTTP/1.1\r\nAuthorization: a\r\nAuthorization: b\r\n\r\n");
    QTest::newRow("length not a number")
        << QByteArray("POST / HTTP/1.1\r\nContent-Length: 1x\r\n\r\n");
  }

  void badOnes() {
    QFETCH(QByteArray, request);
    Parser parser;
    QCOMPARE(parser.feed(request), ParseState::kBad);
    QVERIFY(!parser.error().isEmpty());
  }

  void afterTheEndItStays() {
    Parser parser;
    QCOMPARE(parser.feed("GET /a HTTP/1.1\r\n\r\n"), ParseState::kComplete);
    QCOMPARE(parser.feed("GET /b HTTP/1.1\r\n\r\n"), ParseState::kComplete);
    QCOMPARE(parser.request().path, QByteArray("/a"));
  }

  void theHead() {
    const QByteArray png = head(200, "image/png", std::nullopt);
    QVERIFY(png.startsWith("HTTP/1.1 200 OK\r\n"));
    QVERIFY(png.contains("Content-Type: image/png\r\n"));
    QVERIFY(!png.contains("Content-Length"));
    QVERIFY(png.contains("Cache-Control: no-store\r\n"));
    QVERIFY(png.contains("Connection: close\r\n"));
    QVERIFY(png.endsWith("\r\n\r\n"));

    const QByteArray refused = head(405, "application/json", 2, "GET");
    QVERIFY(refused.startsWith("HTTP/1.1 405 Method Not Allowed\r\n"));
    QVERIFY(refused.contains("Content-Length: 2\r\n"));
    QVERIFY(refused.contains("Allow: GET\r\n"));
    QVERIFY(!png.contains("Access-Control") &&
            !refused.contains("Access-Control"));
  }

  void jsonReplies() {
    const QByteArray done = jsonReply(200, QJsonObject{{"n", 1}});
    QVERIFY(done.startsWith("HTTP/1.1 200 OK\r\n"));
    QVERIFY(done.endsWith("{\"n\":1,\"ok\":true}"));

    const QByteArray missing =
        jsonReply(404, QJsonObject{{"error", "no such route"}});
    QVERIFY(missing.startsWith("HTTP/1.1 404 Not Found\r\n"));
    QVERIFY(missing.endsWith("{\"error\":\"no such route\",\"ok\":false}"));
  }
};

QTEST_GUILESS_MAIN(TestAgentHttp)
#include "tst_agenthttp.moc"

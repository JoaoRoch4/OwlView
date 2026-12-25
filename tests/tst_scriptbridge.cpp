// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QScopeGuard>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTcpSocket>
#include <QTest>
#include <QThread>
#include <memory>
#include <optional>

#include "applog.h"
#include "bridgeserver.h"
#include "bridgetile.h"
#include "localaddress.h"
#include "preferences.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

// Image Board Helper's server as the app runs it: the transport
// (BridgeServer) with the protocol tsc made (src/ts/dist/bridge.mjs, from the
// resources) in Qt's own engine, asked through real sockets. That V4 runs
// the protocol is proven here; the protocol's every case is src/ts's
// (bridge.test.mts).

namespace {

struct Order {
  QString url;
  QString referer;
  QString title;
  bool reduce = false;
  QString postUrl;
  QString postJson;
};

// The managers' stand-in: what was asked of it, and what it answers.
class FakeApp : public owl::connection::bridge::BridgeApp {
 public:
  QString version() const override { return QStringLiteral("1.2.3"); }
  int queueDownload(const QString& url, const QString& referer,
                    const QString& title, bool reduce, const QString& postUrl,
                    const QString& postJson) override {
    orders.append({url, referer, title, reduce, postUrl, postJson});
    return 7;
  }
  std::optional<owl::connection::bridge::BridgeDownload> downloadState(
      int id) const override {
    if (id != 7) return std::nullopt;
    return owl::connection::bridge::BridgeDownload{
        .status = QStringLiteral("done"),
        .progress = 1,
        .file = file,
        .error = {},
        .reduce = {}};
  }
  bool ready() const override { return is_ready; }
  int underWay() const override { return under_way; }
  // The key kept when there is one; never the cookie.
  int saveLogin(const QString& site, const QString& apiKey,
                const QString& cookie) override {
    logins.append({site, apiKey, cookie});
    return apiKey.isEmpty() ? 0 : 1;
  }

  // /v1/known: what the app knows of a post, by its site and id, or by
  // its file's md5.
  QString knownPost(const QString& site, const QString& id,
                    const QString& md5) override {
    ++asked;
    elsewhere = elsewhere || QThread::currentThread() != thread();
    return known.value(site + u' ' + id,
                       known.value(md5, QStringLiteral("none")));
  }
  // /v1/cancel: id 7 runs until cancelled, once.
  bool cancelDownload(int id) override {
    cancelled.append(id);
    return id == 7 && cancelled.count(7) == 1;
  }

  QHash<QString, QString> known;
  int asked = 0;           // knownPost()'s calls,
  bool elsewhere = false;  // and whether one came on another thread.
  QList<int> cancelled;
  QList<QStringList> logins;
  QList<Order> orders;
  QString file = QStringLiteral("/storage/emulated/0/Download/a.mp4");
  bool is_ready = true;
  int under_way = 0;
};

// A request through a socket, written in pieces of chunk bytes (all at once
// for 0), and the whole reply once the server closes.
QByteArray ask(quint16 port, const QByteArray& request, int chunk = 0) {
  QTcpSocket client;
  client.connectToHost(QHostAddress::LocalHost, port);
  if (!QTest::qWaitFor(
          [&] { return client.state() == QAbstractSocket::ConnectedState; },
          5000)) {
    return "(no connection)";
  }
  const qsizetype step = chunk > 0 ? chunk : request.size();
  for (qsizetype i = 0; i < request.size(); i += step) {
    client.write(request.mid(i, step));
    client.flush();
    // The server reads each piece apart.
    if (chunk > 0) QCoreApplication::processEvents();
  }
  QByteArray reply;
  QTest::qWaitFor(
      [&] {
        reply += client.readAll();
        return client.state() == QAbstractSocket::UnconnectedState;
      },
      5000);
  return reply + client.readAll();
}

QByteArray get(const QByteArray& path, const QString& token) {
  return "GET " + path + " HTTP/1.1\r\nAuthorization: Bearer " +
         token.toLatin1() + "\r\n\r\n";
}

QByteArray postTo(const QByteArray& path, const QByteArray& body,
                  const QString& token) {
  return "POST " + path + " HTTP/1.1\r\nAuthorization: Bearer " +
         token.toLatin1() +
         "\r\nContent-Type: application/json\r\nContent-Length: " +
         QByteArray::number(body.size()) + "\r\n\r\n" + body;
}

QByteArray post(const QByteArray& body, const QString& token) {
  return postTo("/v1/download", body, token);
}

int statusOf(const QByteArray& reply) {
  // "HTTP/1.1 200 OK".
  return reply.mid(9, 3).toInt();
}

QByteArray bodyOf(const QByteArray& reply) {
  return reply.mid(reply.indexOf("\r\n\r\n") + 4);
}

QJsonObject json(const QByteArray& reply) {
  return QJsonDocument::fromJson(bodyOf(reply)).object();
}

}  // namespace

class TestScriptBridge : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // The settings' switch starts and stops it; port 0 takes a free one.
  void listensWhileSwitchedOn() {
    owl::core::Preferences prefs(nullptr);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(!server.listening());
    prefs.setScriptBridge(true);
    QTRY_VERIFY(server.listening());
    QVERIFY(server.port() > 0);
    QVERIFY(server.error().isEmpty());
    prefs.setScriptBridge(false);
    QTRY_VERIFY(!server.listening());
  }

  // The tile in the quick settings (BridgeTile.kt): a tap switches the server
  // as the settings do, and the settings say so.
  void aTapOnTheTileSwitchesIt() {
    owl::core::Preferences prefs(nullptr);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTest::qWait(0);
    QVERIFY(!server.listening());
    owl::android::app::BridgeTile::tap(true);
    QTRY_VERIFY(server.listening());
    QVERIFY(prefs.scriptBridge());
    owl::android::app::BridgeTile::tap(false);
    QTRY_VERIFY(!server.listening());
    QVERIFY(!prefs.scriptBridge());
  }

  // The server has threads of its own (the user, 2026-12-23: "Faz esse server
  // rodar na thread propria"): it answers while the screen's is busy.
  void answersWhileTheScreenIsBusy() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray request = get("/v1/status", prefs.bridgeAddress());
    // The first asks the app for its version, once.
    QCOMPARE(statusOf(ask(server.port(), request)), 200);
    // Blocking calls: this thread's loop doesn't turn.
    QTcpSocket client;
    client.connectToHost(QHostAddress::LocalHost, server.port());
    QVERIFY(client.waitForConnected(2000));
    client.write(request);
    QByteArray reply;
    while (client.waitForReadyRead(2000)) reply += client.readAll();
    QCOMPARE(statusOf(reply), 200);
    QCOMPARE(json(reply).value("version").toString(), QStringLiteral("1.2.3"));
  }

  // The app's part of an answer runs on the app's thread, where the managers
  // live, however many there are in a request.
  void theAppIsAskedOnItsOwnThread() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    QJsonArray posts;
    for (int id = 1; id <= 100; ++id) {
      posts.append(QJsonObject{{QStringLiteral("site"), "rule34.xxx"},
                               {QStringLiteral("id"), QString::number(id)}});
    }
    const QByteArray body =
        QJsonDocument(QJsonObject{{QStringLiteral("posts"), posts}}).toJson();
    QElapsedTimer clock;
    clock.start();
    const QByteArray reply =
        ask(server.port(), postTo("/v1/known", body, prefs.bridgeAddress()));
    QCOMPARE(statusOf(reply), 200);
    QCOMPARE(app.asked, 100);
    QVERIFY(!app.elsewhere);
    // The script gives up after 1.5 s.
    QVERIFY2(clock.elapsed() < 1000,
             qPrintable(QString::number(clock.elapsed())));
  }

  // Switched off, or gone, with a request that waits for the app: neither
  // waits for the other.
  void stoppedInTheMiddleOfAnAnswer() {
    owl::core::Preferences prefs(nullptr);
    FakeApp app;
    for (const bool gone : {false, true}) {
      prefs.setScriptBridge(true);
      auto server = std::make_unique<owl::connection::bridge::BridgeServer>(
          &app, nullptr, 0);
      QTRY_VERIFY(server->listening());
      QTcpSocket client;
      client.connectToHost(QHostAddress::LocalHost, server->port());
      QVERIFY(client.waitForConnected(2000));
      client.write(post("{\"url\":\"https://example.com/a.mp4\"}",
                        prefs.bridgeAddress()));
      QVERIFY(client.waitForBytesWritten(2000));
      // It asks the app, whose loop doesn't turn.
      QThread::msleep(100);
      QElapsedTimer clock;
      clock.start();
      if (gone) {
        server.reset();
      } else {
        prefs.setScriptBridge(false);
        QVERIFY(!server->listening());
      }
      QVERIFY(clock.elapsed() < 1000);
    }
    QTest::qWait(20);
    QVERIFY(app.orders.isEmpty());
  }

  // Off and on again on the same port.
  void thePortIsFreeAtOnce() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    int port = 0;
    {
      owl::connection::bridge::BridgeServer any(&app, nullptr, 0);
      QTRY_VERIFY(any.listening());
      port = any.port();
    }
    owl::connection::bridge::BridgeServer server(&app, nullptr,
                                                 static_cast<quint16>(port));
    QTRY_VERIFY(server.listening());
    for (int i = 0; i < 5; ++i) {
      prefs.setScriptBridge(false);
      QVERIFY(!server.listening());
      prefs.setScriptBridge(true);
      QTRY_VERIFY(server.listening());
      QVERIFY(server.error().isEmpty());
    }
  }

  // Where the settings say, and nowhere else: not at 127.0.0.1, which a page
  // or another app would try. A new address leaves the old one empty.
  void listensAtTheAddressOfTheSettings() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app);
    QTRY_VERIFY(server.listening());
    const auto answers = [](const owl::core::LocalAddress& at,
                            const QString& address) {
      QTcpSocket client;
      client.connectToHost(QHostAddress(at.host), at.port);
      if (!client.waitForConnected(500)) return 0;
      client.write(get("/v1/status", address));
      QByteArray reply;
      QTest::qWaitFor(
          [&] {
            reply += client.readAll();
            return client.state() == QAbstractSocket::UnconnectedState;
          },
          3000);
      return statusOf(reply);
    };
    const QString first = prefs.bridgeAddress();
    const auto at = owl::core::LocalAddress::parse(first);
    QCOMPARE(answers(at, first), 200);
    QCOMPARE(answers({QStringLiteral("127.0.0.1"), at.port}, first), 0);
    prefs.newBridgeAddress();
    QTRY_VERIFY(server.listening());
    const QString second = prefs.bridgeAddress();
    QCOMPARE(answers(owl::core::LocalAddress::parse(second), second), 200);
    QCOMPARE(answers(at, first), 0);
    // The notification copies the new one, and nothing with the server off.
    QCOMPARE(server.address(), second);
    prefs.setScriptBridge(false);
    QVERIFY(!server.listening());
    QVERIFY(server.address().isEmpty());
  }

  // The page the script learns the address on needs no address, and leaves
  // the notification asking for one until the script comes with it.
  void servesThePageToConnectOn() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray page = ask(server.port(), "GET /connect HTTP/1.1\r\n\r\n");
    QCOMPARE(statusOf(page), 200);
    QVERIFY(page.contains("\r\nContent-Type: text/html"));
    QVERIFY(page.contains("id=\"ibh\""));
    QVERIFY(!page.contains(prefs.bridgeAddress().toLatin1()));
    QTRY_COMPARE(server.notificationText(),
                 QStringLiteral("Connecting the script · Address ") +
                     prefs.bridgeAddress());
  }

  // The protocol from the resources answers, in Qt's engine.
  void answersTheStatus() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray reply =
        ask(server.port(), get("/v1/status", prefs.bridgeAddress()));
    QVERIFY2(reply.startsWith("HTTP/1.1 200 OK\r\n"), reply.constData());
    QVERIFY(reply.contains("\r\nConnection: close\r\n"));
    QVERIFY(!reply.toLower().contains("access-control-"));
    const QJsonObject body = json(reply);
    QCOMPARE(body.value("ok").toBool(), true);
    QCOMPARE(body.value("app").toString(), QStringLiteral("QtMediaPlayer"));
    QCOMPARE(body.value("version").toString(), QStringLiteral("1.2.3"));
    QCOMPARE(body.value("api").toInt(), 1);
    QTRY_COMPARE(server.status(), QStringLiteral("Status checked"));
  }

  // The script's board login (POST /v1/login) reaches the app, which says
  // what it kept; the notification names it.
  void keepsTheScriptsLogin() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray body =
        "{\"site\":\"rule34.xxx\",\"apiKey\":\"&api_key=ab&user_id=1\","
        "\"cookie\":\"r34_uid=1\"}";
    const QByteArray reply =
        ask(server.port(),
            "POST /v1/login HTTP/1.1\r\nAuthorization: Bearer " +
                prefs.bridgeAddress().toLatin1() +
                "\r\nContent-Type: application/json\r\nContent-Length: " +
                QByteArray::number(body.size()) + "\r\n\r\n" + body);
    QCOMPARE(statusOf(reply), 200);
    QCOMPARE(json(reply).value("apiKey").toBool(), true);
    QCOMPARE(json(reply).value("cookie").toBool(), false);
    QCOMPARE(app.logins.size(), 1);
    QCOMPARE(app.logins.front(),
             (QStringList{QStringLiteral("rule34.xxx"),
                          QStringLiteral("&api_key=ab&user_id=1"),
                          QStringLiteral("r34_uid=1")}));
    QTRY_COMPARE(server.status(), QStringLiteral("Board login received"));
  }

  // The script's log (POST /v1/log; the user, 2026-12-16: "Crie uma
  // janela de log do script"): each line in the app's log under
  // owl.bridge.ibh.script, with its level and the script's own time.
  void writesTheScriptsLog() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    // Received only with Settings' switch on (off by default).
    prefs.setScriptLog(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    // 2026-12-16 10:20:30 UTC.
    const QByteArray body =
        "{\"lines\":[{\"time\":1797416430000,\"level\":\"warn\","
        "\"text\":\"video: decoder busy\"},{\"time\":1797416431000,"
        "\"level\":\"info\",\"text\":\"feed: 42 cards\"}]}";
    const QByteArray reply =
        ask(server.port(),
            "POST /v1/log HTTP/1.1\r\nAuthorization: Bearer " +
                prefs.bridgeAddress().toLatin1() +
                "\r\nContent-Type: application/json\r\nContent-Length: " +
                QByteArray::number(body.size()) + "\r\n\r\n" + body);
    QCOMPARE(statusOf(reply), 200);
    QCOMPARE(json(reply).value("kept").toInt(), 2);
    owl::core::applog::AppLog::instance().flush();
    QList<owl::external::qt::log::Record> script;
    for (const auto& line :
         owl::core::applog::AppLog::instance().ring().since(0)) {
      if (line.record.category == QStringLiteral("owl.bridge.ibh.script")) {
        script.append(line.record);
      }
    }
    QCOMPARE(script.size(), 2);
    QCOMPARE(script.at(0).level, owl::log::Level::kWarning);
    QVERIFY2(
        script.at(0).message.endsWith(QStringLiteral("video: decoder busy")),
        qPrintable(script.at(0).message));
    QCOMPARE(script.at(1).level, owl::log::Level::kInfo);
    // The script's time, not the app's: lines come in batches.
    const QString when = QDateTime::fromMSecsSinceEpoch(1797416431000)
                             .toLocalTime()
                             .toString(QStringLiteral("HH:mm:ss"));
    QVERIFY2(script.at(1).message.startsWith(when),
             qPrintable(script.at(1).message));
    QTRY_COMPARE(server.status(), QStringLiteral("Script log received"));
  }

  // A page's posts in one request (the user, 2026-12-16: "Faz o app já
  // baixar 4 posts de uma vez"): through the real socket and the built
  // protocol, each post reaches the app as /v1/download's would, the one
  // without the file's link by its page.
  void queuesAPagesPosts() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray body =
        "{\"posts\":[{\"post\":{\"url\":\"https://rule34.xxx/"
        "index.php?page=post&s=view&id=11\",\"site\":\"rule34.xxx\","
        "\"id\":\"11\"},\"url\":\"https://x.test/a.jpg\"},{\"post\":"
        "{\"url\":\"https://rule34.xxx/index.php?page=post&s=view&id=12\","
        "\"site\":\"rule34.xxx\",\"id\":\"12\"}}]}";
    const QByteArray reply =
        ask(server.port(),
            "POST /v1/posts HTTP/1.1\r\nAuthorization: Bearer " +
                prefs.bridgeAddress().toLatin1() +
                "\r\nContent-Type: application/json\r\nContent-Length: " +
                QByteArray::number(body.size()) + "\r\n\r\n" + body);
    QCOMPARE(statusOf(reply), 202);
    QCOMPARE(json(reply).value("ids").toArray().size(), 2);
    QCOMPARE(app.orders.size(), 2);
    QCOMPARE(app.orders.at(0).url, QStringLiteral("https://x.test/a.jpg"));
    QCOMPARE(
        app.orders.at(1).url,
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=12"));
    QCOMPARE(app.orders.at(1).title, QStringLiteral("rule34 12"));
    QCOMPARE(app.orders.at(1).postUrl, app.orders.at(1).url);
  }

  // What the app knows of a page's posts (POST /v1/known), each by its
  // site and id, in the order asked.
  void tellsWhatItKnows() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    app.known.insert(QStringLiteral("rule34.xxx 11"), QStringLiteral("saved"));
    app.known.insert(QStringLiteral("rule34.xxx 12"), QStringLiteral("queued"));
    app.known.insert(QStringLiteral("0123456789abcdef0123456789abcdef"),
                     QStringLiteral("saved"));
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray reply =
        ask(server.port(),
            postTo("/v1/known",
                   "{\"posts\":[{\"site\":\"rule34.xxx\",\"id\":\"11\"},"
                   "{\"site\":\"rule34.xxx\",\"id\":\"12\"},"
                   "{\"site\":\"rule34.xxx\",\"id\":\"13\"},"
                   "{\"site\":\"rule34.xxx\",\"id\":\"14\","
                   "\"md5\":\"0123456789ABCDEF0123456789ABCDEF\"}]}",
                   prefs.bridgeAddress()));
    QCOMPARE(statusOf(reply), 200);
    QCOMPARE(json(reply).value("ok").toBool(), true);
    const QJsonArray known = json(reply).value("known").toArray();
    QCOMPARE(known.size(), 4);
    QCOMPARE(known.at(0).toString(), QStringLiteral("saved"));
    QCOMPARE(known.at(1).toString(), QStringLiteral("queued"));
    QCOMPARE(known.at(2).toString(), QStringLiteral("none"));
    // The file's md5 reaches the app, lowercase (the script's ping).
    QCOMPARE(known.at(3).toString(), QStringLiteral("saved"));
    QTRY_COMPARE(server.status(), QStringLiteral("Page checked"));
  }

  // The script stops downloads it asked for (POST /v1/cancel): how many
  // stopped.
  void cancelsDownloads() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray reply =
        ask(server.port(),
            postTo("/v1/cancel", "{\"ids\":[7,8]}", prefs.bridgeAddress()));
    QCOMPARE(statusOf(reply), 200);
    QCOMPARE(json(reply).value("cancelled").toInt(), 1);
    QCOMPARE(app.cancelled, (QList<int>{7, 8}));
    QTRY_COMPARE(server.status(), QStringLiteral("Downloads cancelled"));
  }

  // TCP hands the request over in pieces of any size; the body is UTF-8
  // and reaches the app as text.
  void queuesFromPieces() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    app.under_way = 2;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray body =
        "{\"url\":\"https://api-cdn.rule34.xxx/images/1/a.mp4\",\"referer\":"
        "\"https://rule34.xxx/\",\"title\":\"rule34 a\xc3\xa7\xc3\xa3o "
        "\xf0\x9f\xa6\x8a\",\"reduce\":true}";
    const QByteArray reply =
        ask(server.port(), post(body, prefs.bridgeAddress()), 3);
    QCOMPARE(statusOf(reply), 202);
    QCOMPARE(json(reply).value("id").toInt(), 7);
    QCOMPARE(app.orders.size(), 1);
    QCOMPARE(app.orders.first().url,
             QStringLiteral("https://api-cdn.rule34.xxx/images/1/a.mp4"));
    QCOMPARE(app.orders.first().referer, QStringLiteral("https://rule34.xxx/"));
    QCOMPARE(app.orders.first().title,
             QString::fromUtf8("rule34 a\xc3\xa7\xc3\xa3o \xf0\x9f\xa6\x8a"));
    QVERIFY(app.orders.first().reduce);
    // The notification's text: what came, and the downloads under way.
    QTRY_COMPARE(server.status(),
                 QStringLiteral("Download received · 2 downloads under way"));
  }

  // The script's post reaches the app as its page and gallery-dl's JSON,
  // through the real protocol in V4; none without one.
  void queuesAPost() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray body =
        "{\"url\":\"https://api-cdn.rule34.xxx/images/1/a.mp4\",\"reduce\":"
        "false,\"post\":{\"url\":\"https://rule34.xxx/index.php?page=post&s="
        "view&id=12\",\"site\":\"rule34.xxx\",\"id\":\"12\",\"rating\":"
        "\"Explicit\",\"tags\":{\"artist\":[\"an_artist\"],\"character\":"
        "[],\"copyright\":[],\"metadata\":[],\"general\":[\"blue_sky\"]}}}";
    QCOMPARE(statusOf(ask(server.port(), post(body, prefs.bridgeAddress()))),
             202);
    QCOMPARE(app.orders.size(), 1);
    QCOMPARE(
        app.orders.first().postUrl,
        QStringLiteral("https://rule34.xxx/index.php?page=post&s=view&id=12"));
    const QJsonObject board =
        QJsonDocument::fromJson(app.orders.first().postJson.toUtf8()).object();
    QCOMPARE(board.value("category").toString(), QStringLiteral("rule34"));
    QCOMPARE(board.value("id").toString(), QStringLiteral("12"));
    QCOMPARE(board.value("rating").toString(), QStringLiteral("Explicit"));
    QCOMPARE(board.value("tags_artist").toString(),
             QStringLiteral("an_artist"));
    QCOMPARE(board.value("tags_general").toString(),
             QStringLiteral("blue_sky"));

    const QByteArray plain = "{\"url\":\"https://x/y.mp4\"}";
    QCOMPARE(statusOf(ask(server.port(), post(plain, prefs.bridgeAddress()))),
             202);
    QCOMPARE(app.orders.size(), 2);
    QVERIFY(app.orders.last().postUrl.isEmpty());
    QVERIFY(app.orders.last().postJson.isEmpty());
  }

  // What the app answers crosses as ASCII (JSON escapes), so the Latin-1 of
  // the socket loses nothing and Content-Length is the size.
  void repliesKeepEveryCharacter() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    app.file = QString::fromUtf8(
        "/sdcard/Download/a\xc3\xa7\xc3\xa3o \xf0\x9f\xa6\x8a.mp4");
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray reply =
        ask(server.port(), get("/v1/download/7", prefs.bridgeAddress()));
    QCOMPARE(statusOf(reply), 200);
    for (const char c : reply) QVERIFY(static_cast<unsigned char>(c) < 0x80);
    QVERIFY(reply.contains("\r\nContent-Length: " +
                           QByteArray::number(bodyOf(reply).size()) + "\r\n"));
    QCOMPARE(json(reply).value("file").toString(), app.file);
    QCOMPARE(json(reply).value("status").toString(), QStringLiteral("done"));
    // An id the app doesn't know: its null is a 404.
    QCOMPARE(statusOf(ask(server.port(),
                          get("/v1/download/8", prefs.bridgeAddress()))),
             404);
  }

  // The token is read at each request: a new one shuts the old out at once.
  void aNewTokenShutsTheOldOneOut() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QString old = prefs.bridgeAddress();
    QCOMPARE(statusOf(ask(server.port(), get("/v1/status", old))), 200);
    prefs.newBridgeAddress();
    QVERIFY(prefs.bridgeAddress() != old);
    QTRY_VERIFY(server.listening());
    const QByteArray refused = ask(server.port(), get("/v1/status", old));
    QCOMPARE(statusOf(refused), 401);
    QVERIFY(refused.contains("\r\nWWW-Authenticate: Bearer\r\n"));
    QTRY_COMPARE(server.status(), QStringLiteral("Wrong address refused"));
    QCOMPARE(
        statusOf(ask(server.port(), get("/v1/status", prefs.bridgeAddress()))),
        200);
    QVERIFY(app.orders.isEmpty());
  }

  // The notification shows the token until a request gets past it (the
  // user, 2026-12-07: "o número do token caso não estiver conectado"), and
  // again after a wrong one or a New token, which the script doesn't know.
  void showsTheTokenUntilTheScriptConnects() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QString token = prefs.bridgeAddress();
    QVERIFY(!token.isEmpty());
    QCOMPARE(server.notificationText(),
             QStringLiteral("Waiting for the script · Address ") + token);
    QCOMPARE(statusOf(ask(server.port(), get("/v1/status", token))), 200);
    QTRY_COMPARE(server.notificationText(), QStringLiteral("Status checked"));
    const QString wrong = QStringLiteral("wrongToken");
    QCOMPARE(statusOf(ask(server.port(), get("/v1/status", wrong))), 401);
    QTRY_COMPARE(server.notificationText(),
                 QStringLiteral("Wrong address refused · Address ") + token);
    // A 404 comes only past the token: connected again.
    QCOMPARE(statusOf(ask(server.port(), get("/v1/nothing", token))), 404);
    QTRY_COMPARE(server.notificationText(),
                 QStringLiteral("Unknown download or route"));
    prefs.newBridgeAddress();
    QTRY_VERIFY(server.listening());
    QTRY_COMPARE(server.notificationText(),
                 QStringLiteral("Unknown download or route · Address ") +
                     prefs.bridgeAddress());
  }

  // The debug bridge's token is a secret of its own (CLAUDE.md, "A ponte
  // de debug"): never in the notification. With the script's server on too
  // (a listener apart, since 2026-12-08), the notification is the script's.
  void neverShowsTheDebugToken() {
    const QString debug_token = QStringLiteral("0123456789abcdef");
    owl::connection::bridge::BridgeServer::setDebugOverride(debug_token);
    const auto reset = qScopeGuard([] {
      owl::connection::bridge::BridgeServer::setDebugOverride(QString());
    });
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    QTRY_VERIFY(server.debugPort() > 0);
    QCOMPARE(server.notificationText(),
             QStringLiteral("Waiting for the script · Address ") +
                 prefs.bridgeAddress());
    QVERIFY(!server.notificationText().contains(debug_token));
    // The script's switch off, the debug bridge alone: only its name.
    prefs.setScriptBridge(false);
    QTRY_VERIFY(!server.listening());
    QCOMPARE(server.notificationText(), QStringLiteral("Debug bridge"));
  }

  // Managers not set yet: the protocol's 500, after the token.
  void anAppNotReadyIs500() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    app.is_ready = false;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    QCOMPARE(
        statusOf(ask(server.port(), get("/v1/status", prefs.bridgeAddress()))),
        500);
    QCOMPARE(statusOf(ask(server.port(), get("/v1/status", QString()))), 401);
  }

  // A request the parser refuses still gets JSON, then the connection goes.
  void refusesGarbage() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const QByteArray reply = ask(server.port(), "NONSENSE\r\n\r\n");
    QCOMPARE(statusOf(reply), 400);
    QCOMPARE(json(reply).value("ok").toBool(true), false);
    QCOMPARE(
        statusOf(ask(server.port(), "OPTIONS /v1/download HTTP/1.1\r\n\r\n")),
        405);
  }

  // Another server on the port: switched on, not listening, and why.
  void aTakenPortIsAnError() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer first(&app, nullptr, 0);
    QTRY_VERIFY(first.listening());
    owl::connection::bridge::BridgeServer second(
        &app, nullptr, static_cast<quint16>(first.port()));
    QTRY_VERIFY(!second.error().isEmpty());
    QVERIFY(!second.listening());
    // Still answering on the first.
    QCOMPARE(
        statusOf(ask(first.port(), get("/v1/status", prefs.bridgeAddress()))),
        200);
  }

  // A client that never finishes its request is dropped, however far it
  // got (the userscript itself gives up after 1.5 s).
  void dropsAClientThatStalls() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    QTcpSocket client;
    client.connectToHost(QHostAddress::LocalHost, server.port());
    QTRY_COMPARE(client.state(), QAbstractSocket::ConnectedState);
    client.write("GET /v1/status HTTP/1.1\r\n");
    QTRY_COMPARE_WITH_TIMEOUT(client.state(), QAbstractSocket::UnconnectedState,
                              8000);
    QVERIFY(client.readAll().isEmpty());
  }
};

QTEST_GUILESS_MAIN(TestScriptBridge)
#include "tst_scriptbridge.moc"

// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QCoreApplication>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTcpSocket>
#include <QTest>
#include <optional>

#include "applog.h"
#include "applogcalls.h"
#include "bridgeserver.h"
#include "preferences.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

const QString kToken = QStringLiteral("0123456789abcdef");

// The debug part's stand-in, with DebugBridge's invokables (the JSON text
// app.d.ts's DebugApp answers).
class FakeDebug : public QObject {
  Q_OBJECT

 public:
  Q_INVOKABLE QString state() const {
    return QStringLiteral("{\"memory\":{\"rssKb\":42}}");
  }
  Q_INVOKABLE QString log(double since) const {
    asked_since = since;
    return QStringLiteral("{\"lines\":[],\"last\":0}");
  }
  Q_INVOKABLE QString tree() const { return QStringLiteral("{\"items\":[]}"); }
  Q_INVOKABLE QString gesture(const QString& /*kind*/, double /*x1*/,
                              double /*y1*/, double /*x2*/, double /*y2*/,
                              int /*ms*/) {
    return QStringLiteral("{\"endsInMs\":30}");
  }
  Q_INVOKABLE QString find(const QString& /*name*/) const {
    return QStringLiteral("{\"missing\":true}");
  }
  Q_INVOKABLE QString command(const QString& name, const QString& /*args*/) {
    commanded = name;
    return QStringLiteral("{\"done\":true}");
  }
  Q_INVOKABLE QString systemMissing() const { return missing; }

  mutable double asked_since = -1;
  QString commanded;
  QString missing;
};

// The app as the debug app's ScriptBridge hands it: no managers (the /v1
// calls aren't these tests'), its debug part.
class FakeApp : public owl::connection::bridge::BridgeApp {
 public:
  QString version() const override { return QStringLiteral("1.2.3"); }
  int queueDownload(const QString& /*url*/, const QString& /*referer*/,
                    const QString& /*title*/, bool /*reduce*/,
                    const QString& /*postUrl*/,
                    const QString& /*postJson*/) override {
    return 0;
  }
  std::optional<owl::connection::bridge::BridgeDownload> downloadState(
      int /*id*/) const override {
    return std::nullopt;
  }
  QObject* debug() const override { return debug_part; }

  QObject* debug_part = nullptr;
};

QByteArray ask(quint16 port, const QByteArray& request) {
  QTcpSocket client;
  client.connectToHost(QHostAddress::LocalHost, port);
  if (!QTest::qWaitFor(
          [&] { return client.state() == QAbstractSocket::ConnectedState; },
          5000)) {
    return "(no connection)";
  }
  client.write(request);
  client.flush();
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

QByteArray post(const QByteArray& path, const QByteArray& body) {
  return "POST " + path + " HTTP/1.1\r\nAuthorization: Bearer " +
         kToken.toLatin1() +
         "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" +
         body;
}

int statusOf(const QByteArray& reply) { return reply.mid(9, 3).toInt(); }

// The app's log lines after the one numbered seq (the ring /debug/log
// reads): the bridge logs through AppLog, not Qt's message handler.
QStringList loggedSince(qint64 seq) {
  QStringList texts;
  // The lines go through the log's own thread first.
  owl::core::applog::AppLog::instance().flush();
  for (const auto& line :
       owl::core::applog::AppLog::instance().ring().since(seq))
    texts.append(line.record.message);
  return texts;
}

QJsonObject json(const QByteArray& reply) {
  return QJsonDocument::fromJson(reply.mid(reply.indexOf("\r\n\r\n") + 4))
      .object();
}

}  // namespace

// The debug bridge (docs/superpowers/specs/2026-11-18-ponte-de-debug-
// design.md): a listener of its own beside the script's server (the user,
// 2026-12-08), switched on by the token adb wrote whatever the settings say,
// answering /debug/* alone through the real protocol in Qt's V4. The
// script's server keeps its port and token, and never answers /debug/*.
class TestDebugBridge : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // The settings' switch: on at the start with the app, in its own thread,
  // with a token drawn then; off, it goes and stays off.
  void theSettingsSwitchIt() {
    using owl::connection::bridge::BridgeServer;
    owl::core::Preferences prefs(nullptr);
    prefs.setDebugBridge(true);
    FakeApp app;
    BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.debugPort() > 0);
    QVERIFY(server.debugOn());
    QVERIFY(!server.listening());
    server.switchDebug(false);
    QCOMPARE(server.debugPort(), 0);
    QVERIFY(!server.debugOn());
    QVERIFY(!prefs.debugBridge());
    server.switchDebug(true);
    QTRY_VERIFY(server.debugPort() > 0);
    QVERIFY(prefs.debugBridge());
  }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
    owl::connection::bridge::BridgeServer::setDebugOverride(QString());
  }

  void cleanup() {
    owl::connection::bridge::BridgeServer::setDebugOverride(QString());
  }

  // Image Board Helper's switch off, the debug token set: the debug
  // listener answers /debug/* with its token, the script's stays off, and
  // the /v1 routes aren't the debug listener's.
  void theDebugBridgeListensApart() {
    owl::core::Preferences prefs(nullptr);
    QVERIFY(!prefs.scriptBridge());
    owl::connection::bridge::BridgeServer::setDebugOverride(kToken);
    QVERIFY(owl::connection::bridge::BridgeServer::debugOverride());
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.debugPort() > 0);
    QVERIFY(!server.listening());
    const auto port = static_cast<quint16>(server.debugPort());
    const QByteArray state = ask(port, get("/debug/state", kToken));
    QCOMPARE(statusOf(state), 200);
    QCOMPARE(json(state)
                 .value(QStringLiteral("memory"))
                 .toObject()
                 .value(QStringLiteral("rssKb"))
                 .toInt(),
             42);
    QCOMPARE(statusOf(ask(port, get("/debug/state", QStringLiteral("nope")))),
             401);
    QCOMPARE(statusOf(ask(port, get("/v1/status", kToken))), 404);
    // Only the debug bridge listens: the notification never shows its token.
    QCOMPARE(server.notificationText(), QStringLiteral("Debug bridge"));
  }

  // Both at once, each on its own port with its own token and routes: the
  // script's token, which the notification shows, never reaches /debug/*.
  void bothListenersAtOnce() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    owl::connection::bridge::BridgeServer::setDebugOverride(kToken);
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    QTRY_VERIFY(server.debugPort() > 0);
    const auto script = static_cast<quint16>(server.port());
    const auto bridge = static_cast<quint16>(server.debugPort());
    QVERIFY(script != bridge);
    const QString token = prefs.bridgeAddress();
    QCOMPARE(statusOf(ask(script, get("/v1/status", token))), 200);
    QCOMPARE(statusOf(ask(script, get("/debug/state", token))), 404);
    QCOMPARE(statusOf(ask(script, get("/debug/state", kToken))), 401);
    QCOMPARE(statusOf(ask(bridge, get("/debug/state", kToken))), 200);
    QCOMPARE(statusOf(ask(bridge, get("/debug/state", token))), 401);
    QCOMPARE(statusOf(ask(bridge, get("/v1/status", kToken))), 404);
    // The notification is the script's, its token and never the debug one.
    QVERIFY(!server.notificationText().contains(kToken));
  }

  // The script's switch going off leaves the debug bridge on.
  void theScriptSwitchLeavesTheDebugBridge() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    owl::connection::bridge::BridgeServer::setDebugOverride(kToken);
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    QTRY_VERIFY(server.debugPort() > 0);
    const auto bridge = static_cast<quint16>(server.debugPort());
    prefs.setScriptBridge(false);
    QTRY_VERIFY(!server.listening());
    QCOMPARE(server.debugPort(), static_cast<int>(bridge));
    QCOMPARE(statusOf(ask(bridge, get("/debug/state", kToken))), 200);
    QCOMPARE(server.notificationText(), QStringLiteral("Debug bridge"));
  }

  // The query reaches the log, a command its name.
  void logAndCommand() {
    owl::core::Preferences prefs(nullptr);
    owl::connection::bridge::BridgeServer::setDebugOverride(kToken);
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.debugPort() > 0);
    const auto port = static_cast<quint16>(server.debugPort());
    QCOMPARE(statusOf(ask(port, get("/debug/log?since=5", kToken))), 200);
    QCOMPARE(debug.asked_since, 5.0);
    QCOMPARE(statusOf(ask(port,
                          post("/debug/command", "{\"name\":\"redoThumbs\"}"))),
             200);
    QCOMPARE(debug.commanded, QStringLiteral("redoThumbs"));
  }

  // The log on an open connection: what the ring keeps, then each line as it
  // comes, past the deadline of a request (kConnectionMs, 5 s).
  void theLogStreams() {
    owl::core::Preferences prefs(nullptr);
    owl::connection::bridge::BridgeServer::setDebugOverride(kToken);
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.debugPort() > 0);
    owl::core::applog::info(owl::core::applog::kCore, "before the stream");
    owl::core::applog::AppLog::instance().flush();
    QTcpSocket client;
    client.connectToHost(QHostAddress::LocalHost,
                         static_cast<quint16>(server.debugPort()));
    QTRY_COMPARE(client.state(), QAbstractSocket::ConnectedState);
    client.write(get("/debug/stream", kToken));
    QByteArray got;
    const auto came = [&](const QByteArray& text) {
      got += client.readAll();
      return got.contains(text);
    };
    QTRY_VERIFY(came("owl.core: before the stream\n"));
    QCOMPARE(statusOf(got), 200);
    QTest::qWait(5500);
    QCOMPARE(client.state(), QAbstractSocket::ConnectedState);
    owl::core::applog::info(owl::core::applog::kCore, "after the deadline");
    QTRY_VERIFY(came("owl.core: after the deadline\n"));
    // The other routes answer meanwhile.
    QCOMPARE(statusOf(ask(static_cast<quint16>(server.debugPort()),
                          get("/debug/state", kToken))),
             200);
  }

  // A report of Android's shell: its text once the pool's thread has it, or
  // why there is none. Here there is no shell, and it says so.
  void theSystemReports() {
    owl::core::Preferences prefs(nullptr);
    owl::connection::bridge::BridgeServer::setDebugOverride(kToken);
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.debugPort() > 0);
    const auto port = static_cast<quint16>(server.debugPort());
    const QByteArray memory = ask(port, get("/debug/system/memory", kToken));
    QCOMPARE(statusOf(memory), 200);
    QVERIFY2(memory.endsWith("\r\n\r\n(no shell to ask for memory)\n"),
             memory.constData());
    QCOMPARE(statusOf(ask(port, get("/debug/system/rm", kToken))), 404);
    debug.missing = QStringLiteral("Shizuku is not running");
    const QByteArray none = ask(port, get("/debug/system/memory", kToken));
    QCOMPARE(statusOf(none), 503);
    QCOMPARE(json(none).value(QStringLiteral("error")).toString(),
             debug.missing);
  }

  // The debug routes don't log each request: polling /debug/log would fill
  // the log it reads with its own lines. The script's requests still do.
  void debugRequestsAreNotLogged() {
    owl::core::Preferences prefs(nullptr);
    prefs.setScriptBridge(true);
    owl::connection::bridge::BridgeServer::setDebugOverride(kToken);
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    QTRY_VERIFY(server.debugPort() > 0);
    const qint64 before = owl::core::applog::AppLog::instance().ring().last();
    ask(static_cast<quint16>(server.debugPort()), get("/debug/log", kToken));
    ask(static_cast<quint16>(server.port()),
        get("/v1/status", prefs.bridgeAddress()));
    const QString logged = loggedSince(before).join(u'|');
    QVERIFY2(!logged.contains(QStringLiteral("/debug/")), qPrintable(logged));
    QVERIFY2(logged.contains(QStringLiteral("/v1/status")), qPrintable(logged));
  }

  // No debug part (the release app): 404.
  void noDebugPartIs404() {
    owl::core::Preferences prefs(nullptr);
    owl::connection::bridge::BridgeServer::setDebugOverride(kToken);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.debugPort() > 0);
    QCOMPARE(statusOf(ask(static_cast<quint16>(server.debugPort()),
                          get("/debug/state", kToken))),
             404);
  }

  // Without the debug token, the switch off: nothing listens.
  void noOverrideNoServer() {
    owl::core::Preferences prefs(nullptr);
    QVERIFY(!owl::connection::bridge::BridgeServer::debugOverride());
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTest::qWait(100);
    QVERIFY(!server.listening());
    QCOMPARE(server.debugPort(), 0);
  }

  // A short token never switches it on.
  void aShortTokenIsNone() {
    owl::connection::bridge::BridgeServer::setDebugOverride(
        0, QStringLiteral("short"));
    QVERIFY(!owl::connection::bridge::BridgeServer::debugOverride());
  }
};

QTEST_MAIN(TestDebugBridge)
#include "tst_debugbridge.moc"

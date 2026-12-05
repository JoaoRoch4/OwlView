// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QCoreApplication>
#include <QHostAddress>
#include <QJSValue>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTcpSocket>
#include <QTest>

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

  mutable double asked_since = -1;
  QString commanded;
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
  QJSValue downloadState(int /*id*/) const override {
    return QJSValue(QJSValue::NullValue);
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

QStringList& seen() {
  static QStringList lines;
  return lines;
}

void capture(QtMsgType /*type*/, const QMessageLogContext& /*context*/,
             const QString& text) {
  seen().append(text);
}

QJsonObject json(const QByteArray& reply) {
  return QJsonDocument::fromJson(reply.mid(reply.indexOf("\r\n\r\n") + 4))
      .object();
}

}  // namespace

// The debug bridge on the debug app's server (docs/superpowers/specs/
// 2026-11-18-ponte-de-debug-design.md): switched on by the token adb
// wrote, whatever the settings say, answering /debug/* through the real
// protocol in Qt's V4, and /v1 still.
class TestDebugBridge : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
    owl::connection::bridge::BridgeServer::setDebugOverride(0, QString());
  }

  void cleanup() {
    owl::connection::bridge::BridgeServer::setDebugOverride(0, QString());
  }

  // Image Board Helper's switch off, the debug override on: it listens,
  // with the override's token.
  void theOverrideSwitchesItOn() {
    owl::core::Preferences prefs(nullptr);
    QVERIFY(!prefs.scriptBridge());
    owl::connection::bridge::BridgeServer::setDebugOverride(0, kToken);
    QVERIFY(owl::connection::bridge::BridgeServer::debugOverride());
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const auto port = static_cast<quint16>(server.port());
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
    QCOMPARE(statusOf(ask(port, get("/v1/status", kToken))), 200);
  }

  // The query reaches the log, a command its name.
  void logAndCommand() {
    owl::core::Preferences prefs(nullptr);
    owl::connection::bridge::BridgeServer::setDebugOverride(0, kToken);
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    const auto port = static_cast<quint16>(server.port());
    QCOMPARE(statusOf(ask(port, get("/debug/log?since=5", kToken))), 200);
    QCOMPARE(debug.asked_since, 5.0);
    QCOMPARE(statusOf(ask(port,
                          post("/debug/command", "{\"name\":\"redoThumbs\"}"))),
             200);
    QCOMPARE(debug.commanded, QStringLiteral("redoThumbs"));
  }

  // The debug routes don't log each request: polling /debug/log would fill
  // the log it reads with its own lines.
  void debugRequestsAreNotLogged() {
    owl::core::Preferences prefs(nullptr);
    owl::connection::bridge::BridgeServer::setDebugOverride(0, kToken);
    FakeDebug debug;
    FakeApp app;
    app.debug_part = &debug;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    seen().clear();
    const QtMessageHandler before = qInstallMessageHandler(capture);
    ask(static_cast<quint16>(server.port()), get("/debug/log", kToken));
    ask(static_cast<quint16>(server.port()), get("/v1/status", kToken));
    qInstallMessageHandler(before);
    QVERIFY2(!seen().join(u'|').contains(QStringLiteral("/debug/")),
             qPrintable(seen().join(u'|')));
    QVERIFY(seen().join(u'|').contains(QStringLiteral("/v1/status")));
  }

  // No debug part (the release app): 404.
  void noDebugPartIs404() {
    owl::core::Preferences prefs(nullptr);
    owl::connection::bridge::BridgeServer::setDebugOverride(0, kToken);
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTRY_VERIFY(server.listening());
    QCOMPARE(statusOf(ask(static_cast<quint16>(server.port()),
                          get("/debug/state", kToken))),
             404);
  }

  // Without the override, the switch off: nothing listens.
  void noOverrideNoServer() {
    owl::core::Preferences prefs(nullptr);
    QVERIFY(!owl::connection::bridge::BridgeServer::debugOverride());
    FakeApp app;
    owl::connection::bridge::BridgeServer server(&app, nullptr, 0);
    QTest::qWait(100);
    QVERIFY(!server.listening());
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

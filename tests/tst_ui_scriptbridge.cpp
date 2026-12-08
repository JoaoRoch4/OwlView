// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QClipboard>
#include <QGuiApplication>
#include <QHostAddress>
#include <QJSValue>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTcpSocket>
#include <QTest>
#include <QVariant>

#include "bridgeserver.h"
#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The protocol's app: only the status is asked here.
class FakeApp : public owl::connection::bridge::BridgeApp {
 public:
  QString version() const override { return QStringLiteral("1.2.3"); }
  bool setApiKey(const QString&, const QString&) override { return false; }
  int queueDownload(const QString&, const QString&, const QString&, bool,
                    const QString&, const QString&) override {
    return 0;
  }
  QJSValue downloadState(int) const override {
    return QJSValue(QJSValue::NullValue);
  }
};

// GET /v1/status with token, through a real socket: the reply's status code.
int statusWith(int port, const QString& token) {
  QTcpSocket client;
  client.connectToHost(QHostAddress::LocalHost, static_cast<quint16>(port));
  if (!QTest::qWaitFor(
          [&] { return client.state() == QAbstractSocket::ConnectedState; },
          5000)) {
    return 0;
  }
  client.write("GET /v1/status HTTP/1.1\r\nAuthorization: Bearer " +
               token.toLatin1() + "\r\n\r\n");
  QByteArray reply;
  QTest::qWaitFor(
      [&] {
        reply += client.readAll();
        return client.state() == QAbstractSocket::UnconnectedState;
      },
      5000);
  reply += client.readAll();
  // "HTTP/1.1 200 OK".
  return reply.mid(9, 3).toInt();
}

// The settings' Image Board Helper section on the real server.
struct Scene {
  owl::core::Preferences prefs{
      nullptr};  // The app's singleton, which the section reads.
  FakeApp app;
  owl::connection::bridge::BridgeServer server{&app, nullptr, 0};
  UiHarness ui;  // After the server: its items go first.

  bool open() {
    return ui.load(QStringLiteral("MediaPlayer"),
                   QStringLiteral("ScriptBridgeSettings"),
                   {{QStringLiteral("server"), QVariant::fromValue(&server)}});
  }

  QQuickItem* find(const char* name) const {
    return ui.find(QString::fromLatin1(name));
  }
  QString shownToken() const {
    QQuickItem* token = find("bridgeToken");
    return token ? token->property("text").toString() : QString();
  }
};

}  // namespace

// Image Board Helper's section in the settings (ScriptBridgeSettings.qml),
// as the finger uses it, on a real server.
class TestUiScriptBridge : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // The switch starts the server and shows the token; again, it stops it.
  void theSwitchStartsAndStopsTheServer() {
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* toggle = scene.find("bridgeToggle");
    QVERIFY(toggle);
    QVERIFY(!scene.server.listening());
    // Off: no token in sight (find() also finds hidden items).
    QVERIFY(scene.find("bridgeCopy"));
    QVERIFY(!scene.find("bridgeCopy")->isVisible());
    scene.ui.tap(toggle);
    QTRY_VERIFY(scene.server.listening());
    QVERIFY(scene.prefs.scriptBridge());
    QTRY_VERIFY(scene.find("bridgeCopy")->isVisible());
    QCOMPARE(scene.shownToken(), scene.prefs.bridgeToken());
    QVERIFY(!scene.shownToken().isEmpty());
    scene.ui.shot(QStringLiteral("on"));
    QCOMPARE(statusWith(scene.server.port(), scene.shownToken()), 200);
    scene.ui.tap(toggle);
    QTRY_VERIFY(!scene.server.listening());
    QVERIFY(!scene.prefs.scriptBridge());
  }

  // Copy puts the token where the script's field takes it from.
  void copyPutsTheTokenOnTheClipboard() {
    Scene scene;
    scene.prefs.setScriptBridge(true);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.find("bridgeCopy") &&
                scene.find("bridgeCopy")->isVisible());
    QGuiApplication::clipboard()->clear();
    scene.ui.tap(scene.find("bridgeCopy"));
    QTRY_COMPARE(QGuiApplication::clipboard()->text(),
                 scene.prefs.bridgeToken());
    QCOMPARE(scene.find("bridgeCopy")->property("text").toString(),
             QStringLiteral("Copied"));
  }

  // New token: shown at once, and the old one stops working on the server.
  void aNewTokenReplacesTheOld() {
    Scene scene;
    scene.prefs.setScriptBridge(true);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.server.listening());
    QTRY_VERIFY(scene.find("bridgeNewToken") &&
                scene.find("bridgeNewToken")->isVisible());
    const QString old = scene.shownToken();
    QCOMPARE(statusWith(scene.server.port(), old), 200);
    scene.ui.tap(scene.find("bridgeNewToken"));
    QTRY_VERIFY(scene.shownToken() != old);
    QCOMPARE(scene.shownToken(), scene.prefs.bridgeToken());
    scene.ui.shot(QStringLiteral("new-token"));
    QCOMPARE(statusWith(scene.server.port(), old), 401);
    QCOMPARE(statusWith(scene.server.port(), scene.shownToken()), 200);
    // What the notification says shows under the buttons.
    QTRY_COMPARE(scene.find("bridgeStatus")->property("text").toString(),
                 QStringLiteral("Status checked"));
  }
};

QTEST_MAIN(TestUiScriptBridge)
#include "tst_ui_scriptbridge.moc"

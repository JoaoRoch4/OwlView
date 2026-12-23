// SPDX-License-Identifier: BSD-3-Clause

#include <QAbstractItemModel>
#include <QByteArray>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickItem>
#include <QScopeGuard>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <optional>

#include "applogcalls.h"
#include "boardlogins.h"
#include "bridgeserver.h"
#include "httpstub.h"
#include "mediadb.h"
#include "posttags.h"
#include "preferences.h"
#include "tagapi.h"
#include "tagfile.h"
#include "tagscan.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// The protocol's app: only the status is asked here.
class FakeApp : public owl::connection::bridge::BridgeApp {
 public:
  QString version() const override { return QStringLiteral("1.2.3"); }
  int queueDownload(const QString&, const QString&, const QString&, bool,
                    const QString&, const QString&) override {
    return 0;
  }
  std::optional<owl::connection::bridge::BridgeDownload> downloadState(
      int) const override {
    return std::nullopt;
  }
};

// GET /v1/status with token, through a real socket: the reply's status code.
int statusWith(
    int port, const QString& token,
    const QHostAddress& host = QHostAddress(QHostAddress::LocalHost)) {
  QTcpSocket client;
  client.connectToHost(host, static_cast<quint16>(port));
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

// POST /v1/log with token and body, through a real socket: the status code.
int postLog(int port, const QString& token, const QByteArray& body) {
  QTcpSocket client;
  client.connectToHost(QHostAddress::LocalHost, static_cast<quint16>(port));
  if (!QTest::qWaitFor(
          [&] { return client.state() == QAbstractSocket::ConnectedState; },
          5000)) {
    return 0;
  }
  client.write("POST /v1/log HTTP/1.1\r\nAuthorization: Bearer " +
               token.toLatin1() +
               "\r\nContent-Type: application/json\r\nContent-Length: " +
               QByteArray::number(body.size()) + "\r\n\r\n" + body);
  QByteArray reply;
  QTest::qWaitFor(
      [&] {
        reply += client.readAll();
        return client.state() == QAbstractSocket::UnconnectedState;
      },
      5000);
  reply += client.readAll();
  return reply.mid(9, 3).toInt();
}

// Stands in for the phone's browser.
class Browser : public QObject {
  Q_OBJECT

 public:
  QUrl opened;

 public slots:
  void open(const QUrl& url) { opened = url; }
};

// The settings' Image Board Helper section on the real server.
struct Scene {
  owl::core::Preferences prefs{
      nullptr};  // The app's singleton, which the section reads.
  FakeApp app;
  owl::connection::bridge::BridgeServer server{&app, nullptr, 0};
  // The app's singletons the tags' block reads: the logins first, which the
  // scan follows.
  owl::connection::gallery::BoardLogins logins;
  owl::jobs::TagScan scan{nullptr};
  UiHarness ui;  // After the server: its items go first.

  bool open() {
    return ui.load(QStringLiteral("Ui"), QStringLiteral("ScriptBridgeSettings"),
                   {{QStringLiteral("server"), QVariant::fromValue(&server)}});
  }

  QQuickItem* find(const char* name) const {
    return ui.find(QString::fromLatin1(name));
  }
  /** The messages the server's log window lists, oldest first. */
  QStringList shownLines() const {
    QStringList lines;
    const QQuickItem* list = find("logList");
    if (list == nullptr) return lines;
    const auto* model = list->property("model").value<QAbstractItemModel*>();
    if (model == nullptr) return lines;
    const int role = model->roleNames().key(QByteArrayLiteral("message"));
    for (int row = 0; row < model->rowCount(); ++row) {
      lines.append(model->index(row, 0).data(role).toString());
    }
    return lines;
  }
  QString shownAddress() const {
    QQuickItem* token = find("bridgeAddress");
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
    QCOMPARE(scene.shownAddress(), scene.prefs.bridgeAddress());
    QVERIFY(!scene.shownAddress().isEmpty());
    scene.ui.shot(QStringLiteral("on"));
    QCOMPARE(statusWith(scene.server.port(), scene.shownAddress()), 200);
    scene.ui.tap(toggle);
    QTRY_VERIFY(!scene.server.listening());
    QVERIFY(!scene.prefs.scriptBridge());
  }

  // Connect opens the server's own page in the browser, where the script
  // takes the address (the user, 2026-12-23); the server serves it, without
  // the address in it.
  void connectOpensTheServersPage() {
    Browser browser;
    QDesktopServices::setUrlHandler(QStringLiteral("http"), &browser, "open");
    const auto reset = qScopeGuard(
        [] { QDesktopServices::unsetUrlHandler(QStringLiteral("http")); });
    Scene scene;
    scene.prefs.setScriptBridge(true);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.server.listening());
    QQuickItem* button = scene.find("bridgeConnect");
    QVERIFY(button);
    QTRY_VERIFY(button->isVisible() && button->isEnabled());
    scene.ui.tap(button);
    QCOMPARE(browser.opened, QUrl(QStringLiteral("http://127.0.0.1:%1/connect")
                                      .arg(scene.server.port())));
    scene.ui.shot(QStringLiteral("connect"));
  }

  // The debug bridge has a switch of its own (the user, 2026-12-23), kept in
  // the settings, and the script's server doesn't follow it.
  void theDebugSwitchIsItsOwn() {
    using owl::connection::bridge::BridgeServer;
    // Any free port: this app's own may be another run's.
    BridgeServer::setDebugOverride(QString());
    Scene scene;
    QVERIFY(scene.open());
    QQuickItem* toggle = scene.find("debugBridgeToggle");
    QVERIFY(toggle);
    QVERIFY(!toggle->property("on").toBool());
    scene.ui.tap(toggle);
    QTRY_VERIFY(scene.server.debugPort() > 0);
    QVERIFY(toggle->property("on").toBool());
    QVERIFY(scene.prefs.debugBridge());
    QVERIFY(!scene.server.listening());
    QVERIFY(toggle->property("subtitle")
                .toString()
                .contains(QString::number(scene.server.debugPort())));
    scene.ui.shot(QStringLiteral("debug-on"));
    // Nobody gets in without the token, which the page doesn't show. It
    // listens at an address of the loopback drawn as it was switched on.
    QCOMPARE(statusWith(scene.server.debugPort(), QStringLiteral("x"),
                        QHostAddress(scene.server.debugHost())),
             401);
    scene.ui.tap(toggle);
    QTRY_COMPARE(scene.server.debugPort(), 0);
    QVERIFY(!toggle->property("on").toBool());
    QVERIFY(!scene.prefs.debugBridge());
  }

  // Without rule34's API key the scan can't start, and says what it needs.
  void theTagScanNeedsTheKey() {
    Scene scene;
    scene.logins.clearApiKey(QStringLiteral("rule34.xxx"));
    QVERIFY(scene.open());
    QQuickItem* button = scene.find("tagScanButton");
    QVERIFY(button);
    QVERIFY(!button->isEnabled());
    QVERIFY(scene.find("tagScanStatus")
                ->property("text")
                .toString()
                .contains(QStringLiteral("API key")));
  }

  // With the key the script sent, a tap looks each file kept up by rule34's
  // API (here a server in the test), and the file and the database get the
  // post's tags with their kinds; the block counts it.
  void theTagScanTagsTheFilesKept() {
    const QJsonObject apiPost{
        {QStringLiteral("id"), 1},
        {QStringLiteral("hash"),
         QStringLiteral("e431232a1ac65c22ef3c7da9fa9cdb15")},
        {QStringLiteral("tag_info"),
         QJsonArray{QJsonObject{
             {QStringLiteral("tag"), QStringLiteral("rouge_the_bat")},
             {QStringLiteral("type"), QStringLiteral("character")}}}}};
    HttpStub api;
    api.serve(
        QStringLiteral("/index.php"),
        QJsonDocument(QJsonArray{apiPost}).toJson(QJsonDocument::Compact));
    owl::connection::gallery::tagapi::setApiUrl(
        api.url(QStringLiteral("/index.php")));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // gallery-dl's name: the post's id and md5.
    const QString path = dir.filePath(
        QStringLiteral("rule34_1_e431232a1ac65c22ef3c7da9fa9cdb15.jpg"));
    QVERIFY(
        QFile::copy(QStringLiteral(TESTS_DATA_DIR "/tags/sample.jpg"), path));
    QFile(path).setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    owl::library::database::MediaDb db(
        dir.filePath(QStringLiteral("media.db")));
    {
      Scene scene;
      QVERIFY(scene.logins.setApiKey(
          QStringLiteral("rule34.xxx"),
          QStringLiteral("&api_key=") +
              QStringLiteral("0123456789abcdef").repeated(8) +
              QStringLiteral("&user_id=42")));
      scene.scan.setSource([path] { return QStringList{path}; });
      QVERIFY(scene.open());
      QQuickItem* button = scene.find("tagScanButton");
      QTRY_VERIFY(button->isEnabled());
      scene.ui.tap(button);
      QTRY_VERIFY_WITH_TIMEOUT(
          !scene.scan.running() && scene.scan.checked() == 1, 20000);
      QCOMPARE(scene.scan.tagged(), 1);
      QTRY_VERIFY(scene.find("tagScanStatus")
                      ->property("text")
                      .toString()
                      .contains(QStringLiteral("1 tagged")));
      scene.ui.shot(QStringLiteral("tagscan"));
      scene.logins.clearApiKey(QStringLiteral("rule34.xxx"));
    }
    owl::connection::gallery::tagapi::setApiUrl({});
    const owl::library::post::PostTag rouge{QStringLiteral("character"),
                                            QStringLiteral("rouge_the_bat")};
    const auto kept = db.postOfFile(path);
    QVERIFY(kept.has_value());
    QVERIFY(kept->info.tags.contains(rouge));
    const auto inFile = owl::library::post::readTags(path);
    QVERIFY(inFile.has_value());
    QVERIFY(inFile->tags.contains(rouge));
  }

  // Copy puts the token where the script's field takes it from.
  void copyPutsTheAddressOnTheClipboard() {
    Scene scene;
    scene.prefs.setScriptBridge(true);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.find("bridgeCopy") &&
                scene.find("bridgeCopy")->isVisible());
    QGuiApplication::clipboard()->clear();
    scene.ui.tap(scene.find("bridgeCopy"));
    QTRY_COMPARE(QGuiApplication::clipboard()->text(),
                 scene.prefs.bridgeAddress());
    QCOMPARE(scene.find("bridgeCopy")->property("text").toString(),
             QStringLiteral("Copied"));
  }

  // New address: shown at once, and the old one stops working.
  void aNewAddressReplacesTheOld() {
    Scene scene;
    scene.prefs.setScriptBridge(true);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.server.listening());
    QTRY_VERIFY(scene.find("bridgeNewAddress") &&
                scene.find("bridgeNewAddress")->isVisible());
    const QString old = scene.shownAddress();
    QCOMPARE(statusWith(scene.server.port(), old), 200);
    scene.ui.tap(scene.find("bridgeNewAddress"));
    QTRY_VERIFY(scene.shownAddress() != old);
    QCOMPARE(scene.shownAddress(), scene.prefs.bridgeAddress());
    scene.ui.shot(QStringLiteral("new-address"));
    QTRY_VERIFY(scene.server.listening());
    QCOMPARE(statusWith(scene.server.port(), old), 401);
    QCOMPARE(statusWith(scene.server.port(), scene.shownAddress()), 200);
    // What the notification says shows under the buttons.
    QTRY_COMPARE(scene.find("bridgeStatus")->property("text").toString(),
                 QStringLiteral("Status checked"));
  }
  // The server's log (the user, 2026-12-16: "Crie uma janela de log do
  // script"): a tap opens a window with the server's lines and the
  // script's own, sent by POST /v1/log, and none of the rest of the app's.
  void theLogWindowShowsTheServerAndTheScript() {
    Scene scene;
    scene.prefs.setScriptBridge(true);
    // Received only with Settings' switch on (off by default).
    scene.prefs.setScriptLog(true);
    QVERIFY(scene.open());
    QTRY_VERIFY(scene.server.listening());
    owl::core::applog::info(owl::core::applog::kMedia,
                            "thumbs: not the server's");
    QQuickItem* open = scene.find("bridgeOpenLog");
    QVERIFY(open);
    QTRY_VERIFY(open->isVisible());
    scene.ui.tap(open);
    QTRY_VERIFY(scene.find("logList") && scene.find("logList")->isVisible());
    const QByteArray body =
        "{\"lines\":[{\"time\":1797416430000,\"level\":\"warn\","
        "\"text\":\"video: decoder busy\"}]}";
    QCOMPARE(postLog(scene.server.port(), scene.prefs.bridgeAddress(), body),
             200);
    QTRY_VERIFY(scene.shownLines()
                    .filter(QStringLiteral("video: decoder busy"))
                    .size() == 1);
    QVERIFY(scene.shownLines()
                .filter(QStringLiteral("not the server's"))
                .isEmpty());
    scene.ui.shot(QStringLiteral("log"));
    scene.ui.tap(scene.find("bridgeLogClose"));
    // Closed, the popup leaves the scene: find() no longer sees the list.
    QTRY_VERIFY(scene.find("logList") == nullptr ||
                !scene.find("logList")->isVisible());
  }
};

QTEST_MAIN(TestUiScriptBridge)
#include "tst_ui_scriptbridge.moc"

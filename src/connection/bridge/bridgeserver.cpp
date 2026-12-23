// SPDX-License-Identifier: BSD-3-Clause

#include "bridgeserver.h"

#include <owl/external/qt/async/async.h>
#include <owl/external/qt/async/thread.h>

#include <QByteArray>
#include <QDateTime>
#include <QGuiApplication>
#include <QHostAddress>
#include <QJSEngine>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <utility>

#include "addresses.h"
#include "appexit.h"
#include "applog.h"
#include "applogcalls.h"
#include "logstream.h"
#include "notifications.h"
#include "preferences.h"
#include "resourceaddresses.h"
#include "serveraddresses.h"
#include "systemreports.h"

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

namespace owl::connection::bridge {

namespace {

/**
 * A connection gets this long for its request and the reply, however far it
 * got (Image Board Helper gives up after 1.5 s).
 */
constexpr int kConnectionMs = 5000;
/** The same for a system report, which takes the shell its time. */
constexpr int kReportMs = 40000;
/** Connections open at once; more are closed as they come. */
constexpr int kMaxConnections = 8;
/**
 * Log streams open at once, of those connections: one more ends the oldest,
 * likely a reader that went without a word.
 */
constexpr qsizetype kMaxStreams = 4;
/** The notification changes at most this often. */
constexpr qint64 kNotifyMs = 1000;
/** tsc's output of src/ts/bridge.mts, in the resources (CMakeLists.txt). */
constexpr char kProtocol[] = OWL_BRIDGE_PROTOCOL;

#ifdef Q_OS_ANDROID

/** android/src/com/rocha/owlview/BridgeService.kt. */
constexpr char kService[] = OWL_JNI_CLASS("BridgeService");
/**
 * Its update(): the context, the title, the text, the last contact and the
 * two actions' labels.
 */
constexpr char kUpdate[] =
    "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;J"
    "Ljava/lang/String;Ljava/lang/String;)V";
/** Its start(): update()'s arguments; false when Android refused. */
constexpr char kStart[] =
    "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;J"
    "Ljava/lang/String;Ljava/lang/String;)Z";

QJniObject androidContext() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

#endif

/**
 * The reply when the protocol itself fails (a bug in it, never the app's):
 * still JSON with ok, still no CORS.
 */
QByteArray protocolFailure() {
  const QByteArray body =
      R"({"ok":false,"error":"the server's protocol failed"})";
  return "HTTP/1.1 500 Internal Server Error\r\n"
         "Content-Type: application/json\r\n"
         "Content-Length: " +
         QByteArray::number(body.size()) +
         "\r\nCache-Control: no-store\r\n"
         "X-Content-Type-Options: nosniff\r\n"
         "Connection: close\r\n\r\n" +
         body;
}

}  // namespace

namespace {

/** The debug bridge's port and token; off while the token is empty. */
struct DebugOverride {
  quint16 port = 0;
  QString token;
};

DebugOverride& debugOverrideState() {
  static DebugOverride state;
  return state;
}

/**
 * What dumpsys prints for agents (BridgeService.kt's dump()): the debug
 * bridge's address and token, or nothing. Never in the app's log.
 */
void publishAgent(const QString& line) {
#ifdef Q_OS_ANDROID
  QJniObject::callStaticMethod<void>(
      kService, "setAgent", "(Ljava/lang/String;)V",
      QJniObject::fromString(line).object<jstring>());
#else
  static_cast<void>(line);
#endif
}

}  // namespace

void BridgeServer::setDebugOverride(quint16 port, const QString& token) {
  DebugOverride& state = debugOverrideState();
  state.port = port;
  state.token = token.size() >= kMinDebugToken ? token : QString();
}

bool BridgeServer::debugOverride() {
  return !debugOverrideState().token.isEmpty();
}

BridgeServer::BridgeServer(BridgeApp* app, QObject* parent, quint16 port)
    : QObject(parent), app_(app), wanted_port_(port) {
  setStatus(tr("Waiting for the script"));
  reports_.setMaxThreadCount(1);
  notify_timer_.setSingleShot(true);
  connect(&notify_timer_, &QTimer::timeout, this,
          &BridgeServer::pushNotification);
  if (const owl::core::Preferences* prefs =
          owl::core::Preferences::instance()) {
    connect(prefs, &owl::core::Preferences::scriptBridgeChanged, this,
            &BridgeServer::update);
    // The script still has the old token: the notification shows the new
    // one until a request gets past it.
    connect(prefs, &owl::core::Preferences::bridgeTokenChanged, this, [this] {
      authorized_ = false;
      schedulePush();
    });
  }
  // The tile in the quick settings: what it shows, and its taps.
  connect(this, &BridgeServer::stateChanged, this,
          [this] { tile_.show(listening()); });
  connect(&tile_, &owl::android::app::BridgeTile::asked, this,
          &BridgeServer::switchFromTile);
  // The notification's Close (BridgeService.kt, AppExit.kt).
  owl::android::app::registerAppExit();
  if (qGuiApp) {
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
              if (state == Qt::ApplicationActive) update();
            });
  }
  // Once the app's objects are all made.
  QTimer::singleShot(0, this, &BridgeServer::update);
}

BridgeServer::~BridgeServer() {
  tile_.show(false);
  // The sockets, and the parsers they hold, before the engine goes.
  delete server_;
  server_ = nullptr;
  delete debug_server_;
  debug_server_ = nullptr;
  // One that runs posts back to this: it ends now, not with the shell's.
  reports_.clear();
  if (reports_.activeThreadCount() > 0) systemreports::stop();
  reports_.waitForDone();
}

int BridgeServer::port() const {
  if (server_) return server_->serverPort();
  return wanted_port_;
}

int BridgeServer::debugPort() const {
  if (debug_server_) return debug_server_->serverPort();
  return debugOverrideState().port;
}

void BridgeServer::switchFromTile(bool on) {
  owl::core::Preferences* const prefs = owl::core::Preferences::instance();
  if (!prefs) return;
  from_tile_ = on;
  prefs->setScriptBridge(on);
  // Switched on already in the settings, without a server (the port was
  // taken): another try.
  update();
  from_tile_ = false;
}

void BridgeServer::update() {
  // The app is here because the tile was tapped, with none to answer it.
  if (tile_.takeOpened()) {
    opened_by_tile_ = true;
    if (owl::core::Preferences* const prefs =
            owl::core::Preferences::instance()) {
      prefs->setScriptBridge(true);
    }
  }
  // Each listener on its own: the script's as the settings say, the debug
  // bridge's while its token is set (the user, 2026-12-08: "independente").
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  const bool script = prefs && prefs->scriptBridge();
  if (script && !server_) listen();
  if (!script && server_) close();
  if (!script) setError(QString());
  const bool debug = debugOverride();
  if (debug && !debug_server_) listenDebug();
  if (!debug && debug_server_) closeDebug();
  updateService();
}

bool BridgeServer::loadProtocol() {
  if (engine_) return !protocol_.isError();
  engine_ = std::make_unique<QJSEngine>();
  protocol_ = engine_->importModule(QString::fromLatin1(kProtocol));
  if (protocol_.isError()) {
    owl::core::applog::warning(owl::core::applog::kBridge,
                               "bridge: the protocol didn't load: {}",
                               protocol_.toString());
    return false;
  }
  if (app_) {
    // C++'s to delete: the engine must never collect it.
    QJSEngine::setObjectOwnership(app_, QJSEngine::CppOwnership);
    app_value_ = engine_->newQObject(app_);
  } else {
    app_value_ = QJSValue(QJSValue::NullValue);
  }
  return true;
}

void BridgeServer::listen() {
  // A script that got past the token before must do it again.
  authorized_ = false;
  if (!loadProtocol()) {
    setError(tr("The server's protocol didn't load (%1).")
                 .arg(protocol_.toString()));
    return;
  }
  server_ = new QTcpServer(this);
  connect(server_, &QTcpServer::newConnection, this,
          [this] { accept(Surface::kScript); });
  // The loopback only: nothing on the network reaches it.
  const quint16 port = wanted_port_;
  if (!server_->listen(QHostAddress(QStringLiteral(OWL_BRIDGE_HOST)), port)) {
    const QString why = server_->errorString();
    owl::core::applog::warning(owl::core::applog::kBridge,
                               "bridge: can't listen on {}:{}: {}",
                               OWL_BRIDGE_HOST, port, why);
    delete server_;
    server_ = nullptr;
    setError(tr("Port %1 is taken (%2).").arg(port).arg(why));
    return;
  }
  owl::core::applog::info(owl::core::applog::kBridge,
                          "bridge: listening on {}:{}", OWL_BRIDGE_HOST,
                          server_->serverPort());
  setError(QString());
  emit stateChanged();
}

void BridgeServer::close() {
  // Requests under way get no answer. Deleted now, not later: their parsers
  // are the engine's values, and this may go (with the engine) before a
  // deferred delete would come. Never called from a socket's own signal.
  delete server_;
  server_ = nullptr;
  connections_ = 0;
  notify_timer_.stop();
  owl::core::applog::info(owl::core::applog::kBridge, "bridge: stopped");
  emit stateChanged();
}

void BridgeServer::listenDebug() {
  // listen() says in the settings why the protocol didn't load.
  if (!loadProtocol()) {
    owl::core::applog::warning(
        owl::core::applog::kBridge,
        "bridge: no debug bridge: the protocol didn't load");
    return;
  }
  debug_server_ = new QTcpServer(this);
  connect(debug_server_, &QTcpServer::newConnection, this,
          [this] { accept(Surface::kDebug); });
  const quint16 port = debugOverrideState().port;
  if (!debug_server_->listen(QHostAddress(QStringLiteral(OWL_BRIDGE_HOST)),
                             port)) {
    owl::core::applog::warning(
        owl::core::applog::kBridge,
        "bridge: the debug bridge can't listen on {}:{}: {}", OWL_BRIDGE_HOST,
        port, debug_server_->errorString());
    delete debug_server_;
    debug_server_ = nullptr;
    return;
  }
  owl::core::applog::info(owl::core::applog::kBridge,
                          "bridge: debug bridge listening on {}:{}",
                          OWL_BRIDGE_HOST, debug_server_->serverPort());
  publishAgent(QStringLiteral("agent " OWL_BRIDGE_HOST ":%1 token=%2")
                   .arg(debug_server_->serverPort())
                   .arg(debugOverrideState().token));
}

void BridgeServer::closeDebug() {
  // As close(): deleted now, before the engine could go.
  delete debug_server_;
  debug_server_ = nullptr;
  debug_connections_ = 0;
  owl::core::applog::info(owl::core::applog::kBridge,
                          "bridge: debug bridge stopped");
  publishAgent(QString());
}

void BridgeServer::accept(Surface surface) {
  QTcpServer* server = surface == Surface::kScript ? server_ : debug_server_;
  if (!server) return;
  const int& open =
      surface == Surface::kScript ? connections_ : debug_connections_;
  while (QTcpSocket* socket = server->nextPendingConnection()) {
    if (open >= kMaxConnections) {
      socket->abort();
      socket->deleteLater();
      continue;
    }
    serve(socket, surface);
  }
}

QJSValue BridgeServer::call(const QString& name,
                            const QJSValueList& args) const {
  return protocol_.property(name).call(args);
}

void BridgeServer::serve(QTcpSocket* socket, Surface surface) {
  const bool script = surface == Surface::kScript;
  ++(script ? connections_ : debug_connections_);
  QPointer<QTcpServer> server = script ? server_ : debug_server_;
  connect(socket, &QObject::destroyed, this, [this, server, script] {
    // A socket of a server stopped since doesn't count any more.
    if (!server) return;
    if (script && server == server_) --connections_;
    if (!script && server == debug_server_) --debug_connections_;
  });
  connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
  // However far it got: a client that sends nothing, or never reads.
  auto* deadline = new QTimer(socket);  // The socket's child.
  deadline->setSingleShot(true);
  connect(deadline, &QTimer::timeout, socket, [socket] {
    socket->abort();
    socket->deleteLater();
  });
  deadline->start(kConnectionMs);
  const QJSValue parser = call(QStringLiteral("newParser"), {});
  connect(
      socket, &QTcpSocket::readyRead, socket,
      [this, socket, deadline, parser, script] {
        const QByteArray bytes = socket->readAll();
        // Answered already: one request per connection.
        if (parser.property(QStringLiteral("state")).toString() !=
            QLatin1String("incomplete")) {
          return;
        }
        // The bytes as Latin-1, one character each (bridge.mts).
        const QString state =
            call(QStringLiteral("feed"), {parser, QString::fromLatin1(bytes)})
                .toString();
        if (state == QLatin1String("incomplete")) return;
        // Each listener's own token, and its own routes (bridge.mts's
        // routeOn()): the script's token never reaches /debug/*.
        const owl::core::Preferences* prefs =
            owl::core::Preferences::instance();
        const QString token = !script ? debugOverrideState().token
                              : prefs ? prefs->bridgeToken()
                                      : QString();
        const bool ready = app_ && app_->ready();
        const QJSValue answer = call(
            QStringLiteral("respond"),
            {parser, token, ready ? app_value_ : QJSValue(QJSValue::NullValue),
             script ? QStringLiteral("script") : QStringLiteral("debug")});
        if (answer.isError()) {
          owl::core::applog::warning(owl::core::applog::kBridge,
                                     "bridge: the protocol failed: {}",
                                     answer.toString());
          socket->write(protocolFailure());
          if (script) contact(QStringLiteral("error"));
        } else {
          // None for the debug routes (bridge.mts says why).
          const QString log = answer.property(QStringLiteral("log")).toString();
          if (!log.isEmpty())
            owl::core::applog::info(owl::core::applog::kBridge, "bridge: {}",
                                    log);
          // ASCII from the protocol (its replies escape past it).
          socket->write(
              answer.property(QStringLiteral("http")).toString().toLatin1());
          // The notification tells of the script's requests alone.
          if (script)
            contact(answer.property(QStringLiteral("event")).toString());
          const QJSValue after = answer.property(QStringLiteral("stream"));
          if (after.isNumber()) {
            deadline->stop();
            stream(socket, static_cast<qint64>(after.toNumber()));
            return;
          }
          const QJSValue asked = answer.property(QStringLiteral("report"));
          if (asked.isString()) {
            deadline->start(kReportMs);
            report(socket, asked.toString());
            return;
          }
        }
        socket->disconnectFromHost();
      });
}

void BridgeServer::stream(QTcpSocket* socket, qint64 since) {
  const auto open = debug_server_->findChildren<LogStream*>();
  if (open.size() >= kMaxStreams) {
    if (auto* oldest = qobject_cast<QTcpSocket*>(open.constFirst()->parent())) {
      oldest->abort();
    }
  }
  owl::core::applog::AppLog& log = owl::core::applog::AppLog::instance();
  if (log.levelName() == QLatin1StringView(owl::core::applog::AppLog::kOff)) {
    socket->write(
        "(the log is off: the command log, state=on, switches it "
        "on)\n");
  }
  new LogStream(socket, since, log.feed());  // The socket's child.
}

void BridgeServer::report(QTcpSocket* socket, const QString& name) {
  owl::external::qt::async::start(
      reports_, "system report",
      [this, to = QPointer<QTcpSocket>(socket), name] {
        QMetaObject::invokeMethod(
            this,
            [to, text = systemreports::read(name)] {
              if (!to) return;  // Whoever asked went.
              to->write(text);
              to->disconnectFromHost();
            },
            Qt::QueuedConnection);
      });
}

void BridgeServer::contact(const QString& event) {
  event_ = event;
  contact_ms_ = QDateTime::currentMSecsSinceEpoch();
  // What the status says for each event of the protocol (src/ts), and what
  // the event tells of the token: a table, not a ladder of ifs (the user,
  // 2026-12-07: "procure por pilhas de if e substitua por variant com
  // ponteiro de função ou lambda e array constexpr"). QT_TR_NOOP marks each
  // text for lupdate in this class's context, and tr() translates it below.
  // bridge.mts checks the token before the route, so a route's answer (a
  // 404 too) got past it; a bad request may be refused before it.
  enum class Token : std::uint8_t {
    kPast,    /**< The token was right. */
    kRefused, /**< A wrong token. */
    kUnknown, /**< Refused before the token was read, or failed. */
  };
  struct EventText {
    QLatin1StringView event;
    const char* text;
    Token token;
  };
  static constexpr auto kEventTexts = std::to_array<EventText>({
      {QLatin1StringView("status"), QT_TR_NOOP("Status checked"), Token::kPast},
      {QLatin1StringView("queued"), QT_TR_NOOP("Download received"),
       Token::kPast},
      {QLatin1StringView("progress"), QT_TR_NOOP("Progress checked"),
       Token::kPast},
      {QLatin1StringView("login"), QT_TR_NOOP("Board login received"),
       Token::kPast},
      {QLatin1StringView("log"), QT_TR_NOOP("Script log received"),
       Token::kPast},
      {QLatin1StringView("known"), QT_TR_NOOP("Page checked"), Token::kPast},
      {QLatin1StringView("cancelled"), QT_TR_NOOP("Downloads cancelled"),
       Token::kPast},
      {QLatin1StringView("unauthorized"), QT_TR_NOOP("Wrong token refused"),
       Token::kRefused},
      {QLatin1StringView("notFound"), QT_TR_NOOP("Unknown download or route"),
       Token::kPast},
      {QLatin1StringView("badRequest"), QT_TR_NOOP("Bad request refused"),
       Token::kUnknown},
  });
  const auto found = std::ranges::find_if(
      kEventTexts,
      [this](const EventText& row) { return event_ == row.event; });
  const bool known = found != kEventTexts.end();
  const Token token = known ? found->token : Token::kUnknown;
  if (token != Token::kUnknown) authorized_ = token == Token::kPast;
  QString text = known ? tr(found->text) : tr("A request failed");
  const int under_way = app_ ? app_->underWay() : 0;
  // Spelled out: the app has no translations yet, and tr()'s %n would read
  // "2 download(s)".
  if (under_way == 1) {
    text += QStringLiteral(" · ") + tr("1 download under way");
  } else if (under_way > 1) {
    text += QStringLiteral(" · ") + tr("%1 downloads under way").arg(under_way);
  }
  setStatus(text);
  schedulePush();
}

void BridgeServer::schedulePush() {
  // The newest text when it fires.
  if (notify_timer_.isActive()) return;
  const qint64 since = last_push_.isValid() ? last_push_.elapsed() : kNotifyMs;
  notify_timer_.start(static_cast<int>(std::max<qint64>(0, kNotifyMs - since)));
}

QString BridgeServer::notificationText() const {
  // The debug bridge's token is a secret of its own (CLAUDE.md, "A ponte de
  // debug"): never shown. Its listener alone says only that it is there.
  if (!server_ && debug_server_) return tr("Debug bridge");
  if (authorized_) return status_;
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  const QString token = prefs ? prefs->bridgeToken() : QString();
  if (token.isEmpty()) return status_;
  return status_ + QStringLiteral(" · ") + tr("Token %1").arg(token);
}

void BridgeServer::setStatus(const QString& text) {
  if (text == status_) return;
  status_ = text;
  emit statusChanged();
}

void BridgeServer::pushNotification() {
  last_push_.start();
  // Stopped meanwhile: the notification went with the service.
  if ((!server_ && !debug_server_) || !service_on_) return;
#ifdef Q_OS_ANDROID
  service_errand_.send(
      [texts = notificationTexts()] { tell<void>("update", kUpdate, *texts); });
#endif
}

#ifdef Q_OS_ANDROID
std::unique_ptr<const BridgeServer::NotificationTexts>
BridgeServer::notificationTexts() const {
  return std::make_unique<const NotificationTexts>(NotificationTexts{
      .title = tr("Image Board Helper server"),
      .text = notificationText(),
      .contact_ms = contact_ms_,
      // Firefox, where the script runs (BridgeService.kt).
      .open = tr("Open the script"),
      .close = tr("Close the app"),
  });
}

template <typename T>
T BridgeServer::tell(const char* method, const char* signature,
                     const NotificationTexts& texts) {
  const QJniObject title = QJniObject::fromString(texts.title);
  const QJniObject text = QJniObject::fromString(texts.text);
  const QJniObject open = QJniObject::fromString(texts.open);
  const QJniObject close = QJniObject::fromString(texts.close);
  return QJniObject::callStaticMethod<T>(
      kService, method, signature, androidContext().object(),
      title.object<jstring>(), text.object<jstring>(),
      static_cast<jlong>(texts.contact_ms), open.object<jstring>(),
      close.object<jstring>());
}
#endif

void BridgeServer::updateService() {
#ifdef Q_OS_ANDROID
  // While either listener is on: the debug bridge answers with the app in
  // the background too.
  if (!server_ && !debug_server_) {
    if (service_on_) {
      service_errand_.send([] {
        QJniObject::callStaticMethod<void>(kService, "stop",
                                           "(Landroid/content/Context;)V",
                                           androidContext().object());
      });
      service_on_ = false;
    }
    return;
  }
  // Android refuses a foreground service started from the background (unless
  // the tile was tapped, BridgeTile.kt): the next time the app is on screen
  // (update()). Asked again each time, in
  // case Android stopped it: running, it only gets its notification with the
  // text as it is now (BridgeService.kt).
  const bool active = qGuiApp->applicationState() == Qt::ApplicationActive;
  if (!active && !from_tile_) return;
  // Its notification needs POST_NOTIFICATIONS (Android 13+).
  if (active) owl::android::notify::askForNotifications();
  service_on_ = true;  // Until Android says otherwise.
  owl::external::qt::async::run(
      service_errand_, this,
      [texts = notificationTexts()] {
        return tell<jboolean>("start", kStart, *texts) != JNI_FALSE;
      },
      [this](bool started) {
        // Both listeners may have stopped meanwhile, and the service after.
        service_on_ = started && (server_ || debug_server_);
        if (std::exchange(opened_by_tile_, false) && started && server_) {
          tile_.leave();
        }
        if (started) return;
        owl::core::applog::warning(
            owl::core::applog::kBridge,
            "bridge: Android refused the service; the port answers only while "
            "the app runs in front");
      });
#else
  // No service elsewhere.
  service_on_ = server_ != nullptr || debug_server_ != nullptr;
#endif
}

void BridgeServer::setError(const QString& error) {
  if (error == error_) return;
  error_ = error;
  emit stateChanged();
}

void BridgeApp::scriptLog(double time, const QString& level,
                          const QString& text) const {
  // Not received while Settings' switch is off (Preferences::scriptLog).
  if (const owl::core::Preferences* prefs = owl::core::Preferences::instance();
      prefs && !prefs->scriptLog())
    return;
  namespace applog = owl::core::applog;
  const QString when = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(time))
                           .toLocalTime()
                           .toString(QStringLiteral("HH:mm:ss"));
  // The protocol let through only these four.
  struct Write {
    QLatin1StringView level;
    void (*write)(const QString&, const QString&);
  };
  static constexpr auto kWrites = std::to_array<Write>({
      {QLatin1StringView("debug"),
       [](const QString& at, const QString& words) {
         applog::debug(applog::kIbhScript, "{} {}", at, words);
       }},
      {QLatin1StringView("info"),
       [](const QString& at, const QString& words) {
         applog::info(applog::kIbhScript, "{} {}", at, words);
       }},
      {QLatin1StringView("warn"),
       [](const QString& at, const QString& words) {
         applog::warning(applog::kIbhScript, "{} {}", at, words);
       }},
      {QLatin1StringView("error"),
       [](const QString& at, const QString& words) {
         applog::error(applog::kIbhScript, "{} {}", at, words);
       }},
  });
  const auto found = std::ranges::find_if(
      kWrites, [&level](const Write& row) { return level == row.level; });
  if (found != kWrites.end()) found->write(when, text);
}

}  // namespace owl::connection::bridge

#include "moc_bridgeserver.cpp"  // IWYU pragma: keep

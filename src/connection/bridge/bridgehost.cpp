// SPDX-License-Identifier: BSD-3-Clause

#include "bridgehost.h"

#include <owl/external/qt/async/async.h>

#include <QByteArray>
#include <QEventLoop>
#include <QHash>
#include <QHostAddress>
#include <QJSEngine>
#include <QJSValue>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThreadPool>
#include <QTimer>
#include <chrono>
#include <optional>
#include <utility>

#include "appline.h"
#include "applog.h"
#include "applogcalls.h"
#include "bridgeapp.h"
#include "logstream.h"
#include "protocolapp.h"
#include "resourceaddresses.h"
#include "systemreports.h"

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
/** One request's answer, the app's part included, for the watchdog. */
constexpr std::chrono::seconds kAnswerLimit{5};
/** tsc's output of src/ts/bridge.mts, in the resources (CMakeLists.txt). */
constexpr char kProtocol[] = OWL_BRIDGE_PROTOCOL;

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

/** What the protocol answers a request with. */
struct Reply {
  QByteArray http;
  /** The app's log goes on after it, its lines after this one first. */
  std::optional<qint64> stream;
  /** The system report of this name goes on after it. */
  QString report;
};

/** call() on the thread object lives on, not waited for. */
template <typename F>
void on(QObject& object, F call) {
  QMetaObject::invokeMethod(&object, std::move(call), Qt::QueuedConnection);
}

}  // namespace

/** The listener and its connections, on the one thread. */
class BridgeHost::Net : public QObject {
 public:
  explicit Net(BridgeHost& host) : host_(host) {
    reports_.setMaxThreadCount(1);
  }

  void listen(const QString& host, quint16 port);
  /** The protocol's answer to a connection, unless it went. */
  void answer(quint64 connection, const Reply& reply);
  /** The thread's last words: nothing of it outlives it. */
  void finish();

 private:
  struct Connection {
    QTcpSocket* socket = nullptr;
    QTimer* deadline = nullptr;
  };

  void accept();
  void serve(QTcpSocket* socket);
  /** The app's log on socket from now on, its lines after since first. */
  void stream(QTcpSocket* socket, qint64 since);
  /** The system report name on socket once the shell gave it, then its end. */
  void report(QTcpSocket* socket, const QString& name);

  BridgeHost& host_;
  std::unique_ptr<QTcpServer> server_; /**< Null while it doesn't listen. */
  QHash<quint64, Connection> connections_;
  quint64 last_ = 0;    /**< The newest connection's number. */
  QThreadPool reports_; /**< One system report at a time. */
};

/** The protocol in its engine, on the other. */
class BridgeHost::Script : public QObject {
 public:
  Script(BridgeHost& host, BridgeApp* app) : host_(host), app_(app) {}

  /** Loads the protocol the first time, then has the net listen. */
  void listen(const QString& host, quint16 port);
  /** A connection's next bytes. */
  void feed(quint64 connection, const QByteArray& bytes);
  void forget(quint64 connection) { parsers_.remove(connection); }
  void finish();

 private:
  /** False if it can't be. */
  bool load();
  /** The protocol's export name called with args. */
  QJSValue call(const QString& name, const QJSValueList& args) const {
    return protocol_.property(name).call(args);
  }
  Reply respond(const QJSValue& parser);

  BridgeHost& host_;
  BridgeApp* const app_;
  /** Its values below are declared after it, so they go before it. */
  std::unique_ptr<QJSEngine> engine_;
  std::unique_ptr<ProtocolApp> protocol_app_;
  QJSValue protocol_;  /**< bridge.mjs's exports. */
  QJSValue app_value_; /**< protocol_app_, as JavaScript sees it. */
  /** The requests not whole yet, by connection. */
  QHash<quint64, QJSValue> parsers_;
};

BridgeHost::BridgeHost(BridgeApp* app, Surface surface, const QString& host,
                       quint16 port, const QString& token)
    : surface_(surface),
      token_(token),
      line_(std::make_shared<AppLine>(app)),
      net_(std::make_unique<Net>(*this)),
      script_(std::make_unique<Script>(*this, app)),
      // Each loop returns at once if its thread was already asked to die.
      net_thread_(owl::async::thread<QThread>::create(
          surface == Surface::kScript ? "bridge" : "debug-net",
          [this] {
            QEventLoop().exec();
            net_->finish();
          })),
      script_thread_(owl::async::thread<QThread>::create(
          surface == Surface::kScript ? "bridge-js" : "debug-js", [this] {
            QEventLoop().exec();
            script_->finish();
          })) {
  net_->moveToThread(net_thread_.get());
  script_->moveToThread(script_thread_.get());
  net_thread_->start();
  script_thread_->start();
  on(*script_, [this, host, port] { script_->listen(host, port); });
}

BridgeHost::~BridgeHost() {
  // First: the script's thread may be waiting for this one.
  line_->close();
  script_thread_->ask_to_die();
  net_thread_->ask_to_die();
  script_thread_.reset();
  net_thread_.reset();
}

void BridgeHost::setToken(const QString& token) {
  const owl::core::MutexLocker lock(&mutex_);
  token_ = token;
}

QString BridgeHost::token() const {
  const owl::core::MutexLocker lock(&mutex_);
  return token_;
}

void BridgeHost::Net::listen(const QString& host, quint16 port) {
  auto server = std::make_unique<QTcpServer>();
  // The loopback only: nothing on the network reaches it.
  if (!server->listen(QHostAddress(host), port)) {
    emit host_.failed(Trouble::kPort, server->errorString());
    return;
  }
  server_ = std::move(server);
  connect(server_.get(), &QTcpServer::newConnection, this, &Net::accept);
  emit host_.listening(server_->serverPort());
}

void BridgeHost::Net::finish() {
  // Its sockets with it, each saying so (serve()).
  server_.reset();
  // One that runs ends now, not with the shell's.
  reports_.clear();
  if (reports_.activeThreadCount() > 0) systemreports::stop();
  reports_.waitForDone();
}

void BridgeHost::Net::accept() {
  while (QTcpSocket* socket = server_->nextPendingConnection()) {
    if (connections_.size() >= kMaxConnections) {
      socket->abort();
      socket->deleteLater();
      continue;
    }
    serve(socket);
  }
}

void BridgeHost::Net::serve(QTcpSocket* socket) {
  const quint64 number = ++last_;
  // However far it got: a client that sends nothing, or never reads.
  auto* deadline = new QTimer(socket);  // The socket's child.
  deadline->setSingleShot(true);
  connect(deadline, &QTimer::timeout, socket, [socket] {
    socket->abort();
    socket->deleteLater();
  });
  deadline->start(kConnectionMs);
  connections_.insert(number, {socket, deadline});
  Script* const script = host_.script_.get();
  connect(socket, &QObject::destroyed, this, [this, script, number] {
    connections_.remove(number);
    on(*script, [script, number] { script->forget(number); });
  });
  connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
  connect(socket, &QTcpSocket::readyRead, socket, [socket, script, number] {
    on(*script, [script, number, bytes = socket->readAll()] {
      script->feed(number, bytes);
    });
  });
}

void BridgeHost::Net::answer(quint64 connection, const Reply& reply) {
  const Connection to = connections_.value(connection);
  if (!to.socket) return;
  to.socket->write(reply.http);
  if (reply.stream) {
    to.deadline->stop();
    stream(to.socket, *reply.stream);
    return;
  }
  if (!reply.report.isEmpty()) {
    to.deadline->start(kReportMs);
    report(to.socket, reply.report);
    return;
  }
  to.socket->disconnectFromHost();
}

void BridgeHost::Net::stream(QTcpSocket* socket, qint64 since) {
  const auto open = server_->findChildren<LogStream*>();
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

void BridgeHost::Net::report(QTcpSocket* socket, const QString& name) {
  owl::external::qt::async::start(
      reports_, "system report",
      [this, to = QPointer<QTcpSocket>(socket), name] {
        on(*this, [to, text = systemreports::read(name)] {
          if (!to) return;  // Whoever asked went.
          to->write(text);
          to->disconnectFromHost();
        });
      });
}

bool BridgeHost::Script::load() {
  if (engine_) return !protocol_.isError();
  engine_ = std::make_unique<QJSEngine>();
  protocol_ = engine_->importModule(QString::fromLatin1(kProtocol));
  if (protocol_.isError()) return false;
  protocol_app_ = std::make_unique<ProtocolApp>(host_.line_, app_);
  app_value_ = engine_->newQObject(protocol_app_.get());
  return true;
}

void BridgeHost::Script::listen(const QString& host, quint16 port) {
  if (!load()) {
    emit host_.failed(Trouble::kProtocol, protocol_.toString());
    return;
  }
  Net* const net = host_.net_.get();
  on(*net, [net, host, port] { net->listen(host, port); });
}

void BridgeHost::Script::feed(quint64 connection, const QByteArray& bytes) {
  const owl::async::Busy busy("answer a request", kAnswerLimit);
  auto parser = parsers_.find(connection);
  if (parser == parsers_.end()) {
    parser = parsers_.insert(connection, call(QStringLiteral("newParser"), {}));
  }
  // Answered already: one request per connection.
  if (parser->property(QStringLiteral("state")).toString() !=
      QLatin1String("incomplete")) {
    return;
  }
  // The bytes as Latin-1, one character each (bridge.mts).
  const QString state =
      call(QStringLiteral("feed"), {*parser, QString::fromLatin1(bytes)})
          .toString();
  if (state == QLatin1String("incomplete")) return;
  Net* const net = host_.net_.get();
  on(*net, [net, connection, reply = respond(*parser)] {
    net->answer(connection, reply);
  });
}

Reply BridgeHost::Script::respond(const QJSValue& parser) {
  // Each server's own token, and its own routes (bridge.mts's routeOn()):
  // the script's token never reaches /debug/*.
  const QJSValue answer =
      call(QStringLiteral("respond"),
           {parser, host_.token(),
            protocol_app_->ready() ? app_value_ : QJSValue(QJSValue::NullValue),
            host_.surface_ == Surface::kScript ? QStringLiteral("script")
                                               : QStringLiteral("debug")});
  if (answer.isError()) {
    owl::core::applog::warning(owl::core::applog::kBridge,
                               "bridge: the protocol failed: {}",
                               answer.toString());
    emit host_.contacted(QStringLiteral("error"));
    return {.http = protocolFailure(), .stream = {}, .report = {}};
  }
  // None for the debug routes (bridge.mts says why).
  const QString log = answer.property(QStringLiteral("log")).toString();
  if (!log.isEmpty()) {
    owl::core::applog::info(owl::core::applog::kBridge, "bridge: {}", log);
  }
  emit host_.contacted(answer.property(QStringLiteral("event")).toString());
  Reply reply;
  // ASCII from the protocol (its replies escape past it).
  reply.http = answer.property(QStringLiteral("http")).toString().toLatin1();
  if (const QJSValue after = answer.property(QStringLiteral("stream"));
      after.isNumber()) {
    reply.stream = static_cast<qint64>(after.toNumber());
  }
  if (const QJSValue asked = answer.property(QStringLiteral("report"));
      asked.isString()) {
    reply.report = asked.toString();
  }
  return reply;
}

void BridgeHost::Script::finish() {
  // The engine's values before it, on its own thread.
  parsers_.clear();
  app_value_ = QJSValue();
  protocol_ = QJSValue();
  engine_.reset();
  protocol_app_.reset();
}

}  // namespace owl::connection::bridge

#include "moc_bridgehost.cpp"  // IWYU pragma: keep

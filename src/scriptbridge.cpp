// SPDX-License-Identifier: BSD-3-Clause

#include "scriptbridge.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <memory>

#include "notifications.h"
#include "preferences.h"

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

namespace {

// A connection gets this long for its request and the reply, however far it
// got (Image Board Helper gives up after 1.5 s).
constexpr int kConnectionMs = 5000;
// Connections open at once; more are closed as they come.
constexpr int kMaxConnections = 8;

#ifdef Q_OS_ANDROID

// android/src/com/example/qtmediaplayer/BridgeService.java.
constexpr char kService[] = "com/example/qtmediaplayer/BridgeService";

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}

#endif

// The APK's version name on Android; elsewhere the application's version.
QString appVersion() {
#ifdef Q_OS_ANDROID
  const QString name =
      QJniObject::callStaticObjectMethod(
          kService, "versionName",
          "(Landroid/content/Context;)Ljava/lang/String;", context().object())
          .toString();
  if (!name.isEmpty()) return name;
#endif
  return QCoreApplication::applicationVersion();
}

bridge::JobStatus jobStatus(DownloadManager::Status status) {
  switch (status) {
    case DownloadManager::Queued:
      return bridge::JobStatus::kQueued;
    case DownloadManager::Running:
      return bridge::JobStatus::kRunning;
    case DownloadManager::Done:
      return bridge::JobStatus::kDone;
    case DownloadManager::Failed:
      return bridge::JobStatus::kFailed;
    case DownloadManager::Cancelled:
      return bridge::JobStatus::kCancelled;
  }
  return bridge::JobStatus::kFailed;
}

bridge::Conversion conversion(const ReduceManager::Conversion& state) {
  bridge::Conversion conversion;
  switch (state.stage) {
    case ReduceManager::Conversion::kMeasuring:
      conversion.status = bridge::ConversionStatus::kWaiting;
      return conversion;
    case ReduceManager::Conversion::kFits:
      conversion.status = bridge::ConversionStatus::kFits;
      return conversion;
    case ReduceManager::Conversion::kConverting:
      break;
  }
  conversion.progress = state.progress;
  switch (state.status) {
    case ReduceManager::Queued:
      conversion.status = bridge::ConversionStatus::kQueued;
      break;
    case ReduceManager::Running:
      conversion.status = bridge::ConversionStatus::kRunning;
      break;
    case ReduceManager::Done:
      conversion.status = bridge::ConversionStatus::kDone;
      break;
    case ReduceManager::Failed:
      conversion.status = bridge::ConversionStatus::kFailed;
      break;
    case ReduceManager::Cancelled:
      conversion.status = bridge::ConversionStatus::kCancelled;
      break;
  }
  return conversion;
}

}  // namespace

ScriptBridge::ScriptBridge(QObject* parent)
    : QObject(parent), version_(appVersion()) {
  if (const Preferences* prefs = Preferences::instance()) {
    connect(prefs, &Preferences::scriptBridgeChanged, this,
            &ScriptBridge::update);
  }
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
          [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) update();
          });
  // Once QML has set the managers.
  QTimer::singleShot(0, this, &ScriptBridge::update);
}

ScriptBridge::~ScriptBridge() {
  // The sockets go with the server, while this is still whole.
  delete server_;
  server_ = nullptr;
}

void ScriptBridge::setDownloads(DownloadManager* downloads) {
  if (downloads == downloads_) return;
  downloads_ = downloads;
  emit downloadsChanged();
}

void ScriptBridge::setReducer(ReduceManager* reducer) {
  if (reducer == reducer_) return;
  reducer_ = reducer;
  emit reducerChanged();
}

void ScriptBridge::update() {
  const Preferences* prefs = Preferences::instance();
  const bool wanted = prefs && prefs->scriptBridge();
  if (wanted && !server_) listen();
  if (!wanted && server_) close();
  if (!wanted) setError(QString());
  updateService();
}

void ScriptBridge::listen() {
  server_ = new QTcpServer(this);
  connect(server_, &QTcpServer::newConnection, this, &ScriptBridge::accept);
  // The loopback only: nothing on the network reaches it.
  if (!server_->listen(QHostAddress::LocalHost, bridge::kPort)) {
    const QString why = server_->errorString();
    qWarning("bridge: can't listen on 127.0.0.1:%d: %s", bridge::kPort,
             qPrintable(why));
    delete server_;
    server_ = nullptr;
    setError(tr("Port %1 is taken (%2).").arg(bridge::kPort).arg(why));
    return;
  }
  qInfo("bridge: listening on 127.0.0.1:%d", bridge::kPort);
  setError(QString());
  emit stateChanged();
}

void ScriptBridge::close() {
  server_->close();
  // Requests under way get no answer; their sockets go with the server.
  for (QTcpSocket* socket : server_->findChildren<QTcpSocket*>()) {
    socket->abort();
  }
  server_->deleteLater();
  server_ = nullptr;
  connections_ = 0;
  qInfo("bridge: stopped");
  emit stateChanged();
}

void ScriptBridge::accept() {
  while (QTcpSocket* socket = server_->nextPendingConnection()) {
    if (connections_ >= kMaxConnections) {
      socket->abort();
      socket->deleteLater();
      continue;
    }
    serve(socket);
  }
}

void ScriptBridge::serve(QTcpSocket* socket) {
  ++connections_;
  QPointer<QTcpServer> server = server_;
  connect(socket, &QObject::destroyed, this, [this, server] {
    // A socket of a server stopped since doesn't count any more.
    if (server && server == server_) --connections_;
  });
  connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
  // However far it got: a client that sends nothing, or never reads.
  QTimer::singleShot(kConnectionMs, socket, [socket] {
    socket->abort();
    socket->deleteLater();
  });
  auto parser = std::make_shared<bridge::RequestParser>();
  connect(socket, &QTcpSocket::readyRead, socket, [this, socket, parser] {
    const QByteArray bytes = socket->readAll();
    // Answered already: one request per connection.
    if (parser->state() != bridge::RequestParser::State::kIncomplete) return;
    const auto state = parser->feed(bytes);
    if (state == bridge::RequestParser::State::kIncomplete) return;
    bridge::Reply reply;
    if (state == bridge::RequestParser::State::kComplete) {
      const Preferences* prefs = Preferences::instance();
      const QByteArray token =
          prefs ? prefs->bridgeToken().toLatin1() : QByteArray();
      bridge::Backend* backend = downloads_ ? this : nullptr;
      reply = bridge::route(parser->request(), token, backend);
      qInfo("bridge: %s %s: %d", parser->request().method.constData(),
            parser->request().path.left(64).constData(), reply.status);
    } else {
      reply = bridge::refusal(*parser);
      qInfo("bridge: refused (%d): %s", reply.status,
            qPrintable(parser->error()));
    }
    socket->write(bridge::toHttp(reply));
    socket->disconnectFromHost();
  });
}

int ScriptBridge::queueDownload(const bridge::DownloadOrder& order) {
  if (!downloads_) return 0;
  return downloads_->queue(order.url, order.referer, order.title, order.reduce);
}

std::optional<bridge::DownloadState> ScriptBridge::downloadState(int id) const {
  if (!downloads_) return std::nullopt;
  const std::optional<DownloadManager::State> download = downloads_->state(id);
  if (!download) return std::nullopt;
  bridge::DownloadState state;
  state.status = jobStatus(download->status);
  state.progress = download->progress;
  if (download->status == DownloadManager::Done) {
    state.file = download->file.toLocalFile();
    // The client follows a download asked to be converted until its
    // conversion ends: it always gets one, waiting at first.
    if (download->reduce) {
      state.conversion =
          reducer_ ? conversion(reducer_->conversionOf(download->file))
                   : bridge::Conversion{bridge::ConversionStatus::kFailed};
    }
  } else if (download->status == DownloadManager::Failed) {
    state.error = download->detail;
  }
  return state;
}

void ScriptBridge::updateService() {
#ifdef Q_OS_ANDROID
  if (!server_) {
    if (service_on_) {
      QJniObject::callStaticMethod<void>(
          kService, "stop", "(Landroid/content/Context;)V", context().object());
      service_on_ = false;
    }
    return;
  }
  // Android refuses a foreground service started from the background: the
  // next time the app is on screen (update()). Started again each time,
  // which only posts its notification again, in case Android stopped it.
  if (qGuiApp->applicationState() != Qt::ApplicationActive) return;
  // Its notification needs POST_NOTIFICATIONS (Android 13+).
  askForNotifications();
  const QJniObject title = QJniObject::fromString(tr("Image Board Helper"));
  const QJniObject text = QJniObject::fromString(
      tr("Listening on 127.0.0.1:%1 for the userscript").arg(bridge::kPort));
  const jboolean started = QJniObject::callStaticMethod<jboolean>(
      kService, "start",
      "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)Z",
      context().object(), title.object<jstring>(), text.object<jstring>());
  service_on_ = started != JNI_FALSE;
  if (!service_on_) {
    qWarning(
        "bridge: Android refused the service; the port answers only "
        "while the app runs in front");
  }
#else
  service_on_ = server_ != nullptr;  // No service elsewhere.
#endif
}

void ScriptBridge::setError(const QString& error) {
  if (error == error_) return;
  error_ = error;
  emit stateChanged();
}

#include "moc_scriptbridge.cpp"  // IWYU pragma: keep

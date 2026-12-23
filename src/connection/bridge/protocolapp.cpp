// SPDX-License-Identifier: BSD-3-Clause

#include "protocolapp.h"

#include <QJSEngine>
#include <optional>
#include <utility>

#include "appline.h"
#include "bridgeapp.h"

namespace owl::connection::bridge {

ProtocolDebug::ProtocolDebug(std::shared_ptr<AppLine> line,
                             const BridgeApp* app)
    : line_(std::move(line)), app_(app) {
  // The engine must never collect it: it is ProtocolApp's member.
  QJSEngine::setObjectOwnership(this, QJSEngine::CppOwnership);
}

template <typename... Args>
QString ProtocolDebug::call(const char* method, Args... args) const {
  return line_->ask([app = app_, method, args...] {
    QString answer;
    if (QObject* const debug = app->debug()) {
      QMetaObject::invokeMethod(debug, method, Qt::DirectConnection,
                                qReturnArg(answer), args...);
    }
    return answer;
  });
}

QString ProtocolDebug::state() const { return call("state"); }

QString ProtocolDebug::log(double since) const { return call("log", since); }

QString ProtocolDebug::tree() const { return call("tree"); }

QString ProtocolDebug::gesture(const QString& kind, double x1, double y1,
                               double x2, double y2, int ms) const {
  return call("gesture", kind, x1, y1, x2, y2, ms);
}

QString ProtocolDebug::find(const QString& objectName) const {
  return call("find", objectName);
}

QString ProtocolDebug::command(const QString& name, const QString& args) const {
  return call("command", name, args);
}

QString ProtocolDebug::systemMissing() const { return call("systemMissing"); }

ProtocolApp::ProtocolApp(const std::shared_ptr<AppLine>& line, BridgeApp* app)
    : line_(line), app_(app), debug_(line, app) {
  QJSEngine::setObjectOwnership(this, QJSEngine::CppOwnership);
}

QObject* ProtocolApp::debug() {
  return line_->ask([app = app_] { return app->debug() != nullptr; }) ? &debug_
                                                                      : nullptr;
}

bool ProtocolApp::ready() {
  if (!ready_) ready_ = line_->ask([app = app_] { return app->ready(); });
  return ready_;
}

QString ProtocolApp::version() {
  if (version_.isEmpty()) {
    version_ = line_->ask([app = app_] { return app->version(); });
  }
  return version_;
}

int ProtocolApp::queueDownload(const QString& url, const QString& referer,
                               const QString& title, bool reduce,
                               const QString& postUrl,
                               const QString& postJson) const {
  return line_->ask([app = app_, url, referer, title, reduce, postUrl,
                     postJson] {
    return app->queueDownload(url, referer, title, reduce, postUrl, postJson);
  });
}

QJSValue ProtocolApp::downloadState(int id) const {
  const std::optional<BridgeDownload> download =
      line_->ask([app = app_, id] { return app->downloadState(id); });
  if (!download) return QJSValue(QJSValue::NullValue);
  QJSEngine* const engine = qjsEngine(this);
  QJSValue state = engine->newObject();
  state.setProperty(QStringLiteral("status"), download->status);
  state.setProperty(QStringLiteral("progress"), download->progress);
  state.setProperty(QStringLiteral("file"), download->file);
  state.setProperty(QStringLiteral("error"), download->error);
  QJSValue reduce(QJSValue::NullValue);
  if (download->reduce) {
    reduce = engine->newObject();
    reduce.setProperty(QStringLiteral("status"), download->reduce->status);
    reduce.setProperty(QStringLiteral("progress"), download->reduce->progress);
  }
  state.setProperty(QStringLiteral("reduce"), reduce);
  return state;
}

int ProtocolApp::saveLogin(const QString& site, const QString& apiKey,
                           const QString& cookie) const {
  return line_->ask([app = app_, site, apiKey, cookie] {
    return app->saveLogin(site, apiKey, cookie);
  });
}

QString ProtocolApp::knownPost(const QString& site, const QString& id,
                               const QString& md5) const {
  return line_->ask(
      [app = app_, site, id, md5] { return app->knownPost(site, id, md5); });
}

bool ProtocolApp::cancelDownload(int id) const {
  return line_->ask([app = app_, id] { return app->cancelDownload(id); });
}

void ProtocolApp::scriptLog(double time, const QString& level,
                            const QString& text) const {
  line_->tell(
      [app = app_, time, level, text] { app->scriptLog(time, level, text); });
}

}  // namespace owl::connection::bridge

#include "moc_protocolapp.cpp"  // IWYU pragma: keep

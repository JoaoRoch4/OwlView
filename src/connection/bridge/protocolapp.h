// SPDX-License-Identifier: BSD-3-Clause

#ifndef PROTOCOLAPP_H
#define PROTOCOLAPP_H

#include <QJSValue>
#include <QObject>
#include <QString>
#include <memory>

namespace owl::connection::bridge {

class AppLine;
class BridgeApp;

/**
 * src/ts/app.d.ts's DebugApp on the server's thread: each call is the same
 * one of BridgeApp::debug(), by name, on the app's.
 */
class ProtocolDebug : public QObject {
  Q_OBJECT

 public:
  ProtocolDebug(std::shared_ptr<AppLine> line, const BridgeApp* app);

  Q_INVOKABLE QString state() const;
  Q_INVOKABLE QString log(double since) const;
  Q_INVOKABLE QString tree() const;
  Q_INVOKABLE QString gesture(const QString& kind, double x1, double y1,
                              double x2, double y2, int ms) const;
  Q_INVOKABLE QString find(const QString& objectName) const;
  Q_INVOKABLE QString command(const QString& name, const QString& args) const;
  Q_INVOKABLE QString systemMissing() const;

 private:
  template <typename... Args>
  QString call(const char* method, Args... args) const;

  const std::shared_ptr<AppLine> line_;
  const BridgeApp* const app_;
};

/**
 * src/ts/app.d.ts's BridgeApp as the protocol calls it, from JavaScript on
 * the server's thread: each call is asked of the app on its own (AppLine).
 * What never changes is asked once, so the script's check of the server
 * (GET /v1/status) and an agent's log (GET /debug/stream) are answered
 * whatever the screen is busy with.
 */
class ProtocolApp : public QObject {
  Q_OBJECT
  /** Null without a debug bridge. */
  Q_PROPERTY(QObject* debug READ debug CONSTANT FINAL)

 public:
  /** app outlives this. */
  ProtocolApp(const std::shared_ptr<AppLine>& line, BridgeApp* app);

  QObject* debug();
  /** Not the protocol's: BridgeApp::ready(). */
  bool ready();

  Q_INVOKABLE QString version();
  Q_INVOKABLE int queueDownload(const QString& url, const QString& referer,
                                const QString& title, bool reduce,
                                const QString& postUrl,
                                const QString& postJson) const;
  /** The contract's AppDownloadState, or null. */
  Q_INVOKABLE QJSValue downloadState(int id) const;
  Q_INVOKABLE int saveLogin(const QString& site, const QString& apiKey,
                            const QString& cookie) const;
  Q_INVOKABLE QString knownPost(const QString& site, const QString& id,
                                const QString& md5) const;
  Q_INVOKABLE bool cancelDownload(int id) const;
  /** Written on the app's thread, not waited for: the lines come by fifties. */
  Q_INVOKABLE void scriptLog(double time, const QString& level,
                             const QString& text) const;

 private:
  const std::shared_ptr<AppLine> line_;
  BridgeApp* const app_;
  ProtocolDebug debug_;
  QString version_;
  bool ready_ = false;
  bool has_debug_ = false;
};

}  // namespace owl::connection::bridge

#endif  // PROTOCOLAPP_H

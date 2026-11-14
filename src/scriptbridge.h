// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCRIPTBRIDGE_H
#define SCRIPTBRIDGE_H

#include <qqmlregistration.h>

#include <QObject>
#include <QPointer>
#include <QString>
#include <optional>

#include "bridgeprotocol.h"
#include "downloadmanager.h"
#include "reducemanager.h"

class QTcpServer;
class QTcpSocket;

// Image Board Helper's server (the user's userscript, root CLAUDE.md): an
// HTTP server on 127.0.0.1:8745 only, while the settings switch it on
// (Preferences::scriptBridge), through which the script queues a download
// with the site as Referer (its fast file host wants it, and an intent can't
// send it) and follows it and its conversion. The protocol and the routes
// are bridgeprotocol.h's; this is the socket around them and the managers
// behind them. One request per connection, dropped after a few seconds
// however far it got. On Android a foreground service (BridgeService.java)
// with an ongoing notification keeps the app from being frozen in the
// background, so the port answers while the user is in Firefox; it is
// started while the app is on screen (Android refuses it from the
// background), at start and when switched on.
class ScriptBridge : public QObject, private bridge::Backend {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(DownloadManager* downloads READ downloads WRITE setDownloads NOTIFY
                 downloadsChanged FINAL)
  Q_PROPERTY(ReduceManager* reducer READ reducer WRITE setReducer NOTIFY
                 reducerChanged FINAL)
  // The port answers.
  Q_PROPERTY(bool listening READ listening NOTIFY stateChanged FINAL)
  // Why it doesn't while switched on (the port taken); empty otherwise.
  Q_PROPERTY(QString error READ error NOTIFY stateChanged FINAL)
  Q_PROPERTY(int port READ port CONSTANT FINAL)

 public:
  explicit ScriptBridge(QObject* parent = nullptr);
  ~ScriptBridge() override;
  ScriptBridge(const ScriptBridge&) = delete;
  ScriptBridge& operator=(const ScriptBridge&) = delete;

  DownloadManager* downloads() const { return downloads_; }
  void setDownloads(DownloadManager* downloads);
  ReduceManager* reducer() const { return reducer_; }
  void setReducer(ReduceManager* reducer);
  bool listening() const { return server_ != nullptr; }
  QString error() const { return error_; }
  int port() const { return bridge::kPort; }

 signals:
  void downloadsChanged();
  void reducerChanged();
  void stateChanged();

 private:
  // bridge::Backend, over the managers.
  QString version() const override { return version_; }
  int queueDownload(const bridge::DownloadOrder& order) override;
  std::optional<bridge::DownloadState> downloadState(int id) const override;

  // Listens or stops as the settings say, and starts the service while the
  // app is on screen; again each time the app comes back to the screen (a
  // port taken before may be free now).
  void update();
  void listen();
  void close();
  void accept();
  void serve(QTcpSocket* socket);
  void updateService();
  void setError(const QString& error);

  QPointer<DownloadManager> downloads_;
  QPointer<ReduceManager> reducer_;
  QTcpServer* server_ = nullptr;  // While listening.
  int connections_ = 0;           // Sockets open.
  QString error_;
  const QString version_;
  bool service_on_ = false;
};

#endif  // SCRIPTBRIDGE_H

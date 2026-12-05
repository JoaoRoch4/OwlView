// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCRIPTBRIDGE_H
#define SCRIPTBRIDGE_H

#include <qqmlregistration.h>

#include <QObject>
#include <QPointer>

#include "bridgeserver.h"
#include "debugbridge.h"
#include "downloadmanager.h"
#include "reducemanager.h"

namespace owl::connection::bridge {

/**
 * The app's side of Image Board Helper's server (the userscript, root
 * CLAUDE.md): BridgeServer, with what its protocol asks answered from the
 * managers. Main.qml makes one and hands it the managers; the settings show
 * its server. The script queues a download with the site as Referer (its
 * fast file host wants it, and an intent can't send it) and follows it and
 * its conversion.
 */
class ScriptBridge : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(owl::jobs::DownloadManager* downloads READ downloads WRITE
                 setDownloads NOTIFY downloadsChanged FINAL)
  Q_PROPERTY(owl::jobs::ReduceManager* reducer READ reducer WRITE setReducer
                 NOTIFY reducerChanged FINAL)
  Q_PROPERTY(
      owl::connection::bridge::BridgeServer* server READ server CONSTANT FINAL)
  /**
   * The debug app's DebugBridge (Main.qml's): handed to the protocol while
   * the debug bridge is on (BridgeServer::debugOverride).
   */
  Q_PROPERTY(owl::connection::bridge::DebugBridge* debug READ debug WRITE
                 setDebug NOTIFY debugChanged FINAL)

 public:
  explicit ScriptBridge(QObject* parent = nullptr);
  ~ScriptBridge() override;
  ScriptBridge(const ScriptBridge&) = delete;
  ScriptBridge& operator=(const ScriptBridge&) = delete;

  owl::jobs::DownloadManager* downloads() const { return downloads_; }
  void setDownloads(owl::jobs::DownloadManager* downloads);
  owl::jobs::ReduceManager* reducer() const { return reducer_; }
  void setReducer(owl::jobs::ReduceManager* reducer);
  BridgeServer* server() const { return server_; }
  DebugBridge* debug() const { return debug_; }
  void setDebug(DebugBridge* debug);

 signals:
  void downloadsChanged();
  void reducerChanged();
  void debugChanged();

 private:
  QPointer<owl::jobs::DownloadManager> downloads_;
  QPointer<owl::jobs::ReduceManager> reducer_;
  QPointer<DebugBridge> debug_;
  BridgeApp* app_;       /**< Over the managers; a child. */
  BridgeServer* server_; /**< A child, deleted first: it calls into app_. */
};

}  // namespace owl::connection::bridge

#endif  // SCRIPTBRIDGE_H

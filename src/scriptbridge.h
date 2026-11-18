// SPDX-License-Identifier: BSD-3-Clause

#ifndef SCRIPTBRIDGE_H
#define SCRIPTBRIDGE_H

#include <qqmlregistration.h>

#include <QObject>
#include <QPointer>

#include "bridgeserver.h"
#include "downloadmanager.h"
#include "reducemanager.h"

// The app's side of Image Board Helper's server (the userscript, root
// CLAUDE.md): BridgeServer, with what its protocol asks answered from the
// managers. Main.qml makes one and hands it the managers; the settings show
// its server. The script queues a download with the site as Referer (its
// fast file host wants it, and an intent can't send it) and follows it and
// its conversion.
class ScriptBridge : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(DownloadManager* downloads READ downloads WRITE setDownloads NOTIFY
                 downloadsChanged FINAL)
  Q_PROPERTY(ReduceManager* reducer READ reducer WRITE setReducer NOTIFY
                 reducerChanged FINAL)
  Q_PROPERTY(BridgeServer* server READ server CONSTANT FINAL)

 public:
  explicit ScriptBridge(QObject* parent = nullptr);
  ~ScriptBridge() override;
  ScriptBridge(const ScriptBridge&) = delete;
  ScriptBridge& operator=(const ScriptBridge&) = delete;

  DownloadManager* downloads() const { return downloads_; }
  void setDownloads(DownloadManager* downloads);
  ReduceManager* reducer() const { return reducer_; }
  void setReducer(ReduceManager* reducer);
  BridgeServer* server() const { return server_; }

 signals:
  void downloadsChanged();
  void reducerChanged();

 private:
  QPointer<DownloadManager> downloads_;
  QPointer<ReduceManager> reducer_;
  BridgeApp* app_;        // Over the managers; a child.
  BridgeServer* server_;  // A child, deleted first: it calls into app_.
};

#endif  // SCRIPTBRIDGE_H

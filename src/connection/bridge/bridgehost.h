// SPDX-License-Identifier: BSD-3-Clause

#ifndef BRIDGEHOST_H
#define BRIDGEHOST_H

#include <owl/external/qt/async/thread.h>

#include <QObject>
#include <QString>
#include <QtGlobal>
#include <cstdint>
#include <memory>

#include "threadsafety.h"

namespace owl::connection::bridge {

class AppLine;
class BridgeApp;

/**
 * One of BridgeServer's two servers, its sockets and its protocol each on a
 * thread of its own while it is on (the user, 2026-12-23: "Faz esse server
 * rodar na thread propria", "cria até mais uma thread só para o motor de
 * JavaScript", and of the debug bridge, "põe em outra thread também"):
 *
 * - "bridge" (or "debug-net") has the listener and the connections. It never
 *   waits for anybody: a slow answer holds its own connection alone.
 * - "bridge-js" (or "debug-js") has the QJSEngine with src/ts/bridge.mts in
 *   it, which reads each request and writes its reply. What it asks of the
 *   app it waits for (ProtocolApp, AppLine).
 *
 * The two tell each other things, by queued calls. The GUI thread waits for
 * neither but as this goes, and then neither waits for it. It listens from
 * its making to its end, whose requests under way get no answer.
 */
class BridgeHost : public QObject {
  Q_OBJECT

 public:
  /** Which server it is: bridge.mts's Surface. */
  enum class Surface : std::uint8_t {
    kScript, /**< The script's: /v1/…, the settings' token. */
    kDebug,  /**< The debug bridge: /debug/…, its own token. */
  };
  enum class Trouble : std::uint8_t {
    kProtocol, /**< The JavaScript didn't load. */
    kPort,     /**< Something else listens there. */
  };

  /**
   * Listens at host, an address of the loopback, on port (0: any free one)
   * for requests that bring token:
   * listening() or failed() comes. app answers on this thread, and outlives
   * this.
   */
  BridgeHost(BridgeApp* app, Surface surface, const QString& host, quint16 port,
             const QString& token);
  ~BridgeHost() override;
  BridgeHost(const BridgeHost&) = delete;
  BridgeHost& operator=(const BridgeHost&) = delete;

  /** What a request must bring from the next one on. */
  void setToken(const QString& token) OWL_EXCLUDES(mutex_);

 signals:
  void listening(int port);
  void failed(owl::connection::bridge::BridgeHost::Trouble trouble,
              const QString& why);
  /** A request answered: bridge.mts's BridgeEvent. */
  void contacted(const QString& event);

 private:
  class Net;
  class Script;

  QString token() const OWL_EXCLUDES(mutex_);

  const Surface surface_;
  mutable owl::core::Mutex mutex_{"the bridge's token"};
  QString token_ OWL_GUARDED_BY(mutex_);
  const std::shared_ptr<AppLine> line_;
  // Each lives on its thread, and is let go of once both threads ended: they
  // post to each other to the last.
  std::unique_ptr<Net> net_;
  std::unique_ptr<Script> script_;
  std::unique_ptr<owl::async::thread<QThread>> net_thread_;
  std::unique_ptr<owl::async::thread<QThread>> script_thread_;
};

}  // namespace owl::connection::bridge

#endif  // BRIDGEHOST_H

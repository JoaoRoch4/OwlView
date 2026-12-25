// SPDX-License-Identifier: BSD-3-Clause

#ifndef BRIDGESERVER_H
#define BRIDGESERVER_H

#include <owl/async/errand.h>
#include <qqmlregistration.h>

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QtGlobal>
#include <cstdint>
#include <memory>
#include <optional>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

#include "bridgeapp.h"
#include "bridgehost.h"
#include "bridgetile.h"
#include "localaddress.h"
#include "serveraddresses.h"

namespace owl::connection::bridge {

/**
 * Image Board Helper's server (the user's userscript, root CLAUDE.md): an
 * HTTP server on the phone alone (Preferences::bridgeAddress), while the
 * settings switch it on (Preferences::scriptBridge). This is what the app sees
 * of it, on the GUI thread: whether it is on, its status and its service. The
 * sockets and the protocol (src/ts/bridge.mts, in a QJSEngine of its own) are
 * BridgeHost's, two threads of each server's while it is on. On
 * Android a foreground
 * service (BridgeService.kt) with an ongoing notification keeps the app alive
 * in the background, so the port answers while the user is in Firefox; the
 * notification says what the last request did and when, and the address until
 * a request comes with it, and its actions copy that address, switch the
 * server off and close the app.
 *
 * The debug app's debug bridge (/debug/…, DebugBridge) is a second listener
 * of the same server, at an address, on a port and with a token drawn as it
 * is switched on (localaddress.h), whatever the settings say of the script's
 * (the user, 2026-12-08): the script's stays at the settings' address. Each
 * listener answers its own routes alone (bridge.mts's routeOn()), so the
 * script's token, which the notification shows, never reaches /debug/…. The
 * service runs while either listens.
 */
class BridgeServer : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("ScriptBridge makes it")
  /** The script's server answers (the debug listener is apart). */
  Q_PROPERTY(bool listening READ listening NOTIFY stateChanged FINAL)
  /**
   * Why it doesn't while switched on (the port taken, the protocol not
   * loaded); empty otherwise.
   */
  Q_PROPERTY(QString error READ error NOTIFY stateChanged FINAL)
  /**
   * The debug bridge is on, by the settings or --debug-bridge, and where: 0
   * while it doesn't listen, debugError says why.
   */
  Q_PROPERTY(bool debugOn READ debugOn NOTIFY debugChanged FINAL)
  Q_PROPERTY(QString debugHost READ debugHost NOTIFY debugChanged FINAL)
  Q_PROPERTY(int debugPort READ debugPort NOTIFY debugChanged FINAL)
  Q_PROPERTY(QString debugError READ debugError NOTIFY debugChanged FINAL)
  Q_PROPERTY(int port READ port NOTIFY stateChanged FINAL)
  /**
   * The notification's text: what the last request did, and the downloads
   * under way.
   */
  Q_PROPERTY(QString status READ status NOTIFY statusChanged FINAL)

 public:
  /** A debug token shorter than this switches nothing on. */
  static constexpr int kMinDebugToken = 16;

  /**
   * The debug bridge on for this run (--debug-bridge; the tests), whatever
   * the settings say: every server's debug listener answers /debug/… on host,
   * at any free port, with token, of kMinDebugToken or more. An empty or
   * short token clears it.
   */
  static void setDebugOverride(
      const QString& token,
      const QString& host = QStringLiteral(OWL_BRIDGE_HOST));
  static bool debugOverride();

  /**
   * app answers the protocol's calls, and outlives this. port is the tests':
   * at 127.0.0.1 there (0: any free one) in place of the settings' address.
   */
  explicit BridgeServer(BridgeApp* app, QObject* parent = nullptr,
                        std::optional<quint16> port = std::nullopt);
  ~BridgeServer() override;
  BridgeServer(const BridgeServer&) = delete;
  BridgeServer& operator=(const BridgeServer&) = delete;

  bool listening() const { return script_.port > 0; }
  QString error() const { return error_; }
  /** The script's server's port (the settings show it). */
  int port() const;
  bool debugOn() const { return debugOverride(); }
  /** Drawn as it was switched on in the settings (localaddress.h). */
  QString debugHost() const;
  int debugPort() const { return debug_.port; }
  QString debugError() const { return debug_error_; }
  /**
   * The debug bridge on or off, now and in the settings; off ends a run's
   * --debug-bridge too.
   */
  Q_INVOKABLE void switchDebug(bool on);
  /**
   * Opens the server's own page in Firefox, else in the phone's browser,
   * where the userscript reads the address (the user, 2026-12-23: "Sim e o
   * host pode ser o proprio app"; bridge.mts's CONNECT_PAGE). Nothing while
   * it doesn't listen.
   */
  Q_INVOKABLE void connectScript();
  /**
   * The address the script needs, which the notification's action copies;
   * empty while its server doesn't listen.
   */
  QString address() const;
  QString status() const { return status_; }
  /**
   * The notification's text: the status, and the address while no request
   * since the server started came with it (the user, 2026-12-07: "o número
   * do token caso não estiver conectado"): none yet, the last one refused,
   * or a new address the script doesn't know. Never the debug bridge's token.
   */
  QString notificationText() const;

 signals:
  void stateChanged();
  void statusChanged();
  void debugChanged();

 private:
  /**
   * Listens or stops as the settings say, and starts the service while the
   * app is on screen; again each time the app comes back to the screen (a
   * port taken before may be free now).
   */
  void update();
  using Surface = BridgeHost::Surface;

  /** A server as the GUI thread knows it. */
  struct Listener {
    std::unique_ptr<BridgeHost> host; /**< Its threads, while it is on. */
    int port = 0;                     /**< Where it listens; 0 until then. */
    int turn = 0; /**< Each host's number: an older one's word is stale. */
  };
  Listener& listener(Surface surface) {
    return surface == Surface::kScript ? script_ : debug_;
  }
  /** Its host, which listens: hostListens() or hostFailed() comes. */
  void listen(Surface surface, const QString& host, quint16 port,
              const QString& token);
  void close(Surface surface);
  /** Where the script's server is to be. */
  owl::core::LocalAddress scriptAddress() const;
  void hostListens(Surface surface, int port);
  void hostFailed(Surface surface, BridgeHost::Trouble trouble,
                  const QString& why);
  /** A request answered: the notification follows, at most once a second. */
  void contact(const QString& event);
  void setStatus(const QString& text);
  /** The notification again, with its newest text, at most once a second. */
  void schedulePush();
  void pushNotification();
  /** The service with the listeners; after a tap, from the background too. */
  void updateService();
  /** A tap on the quick settings' tile (BridgeTile). */
  void switchFromTile(bool on);
  void setError(const QString& error);
  void setDebugError(const QString& error);
#ifdef Q_OS_ANDROID
  /** What BridgeService.kt's start() and update() show. */
  struct NotificationTexts {
    QString title;
    QString text; /**< notificationText(). */
    qint64 contact_ms = 0;
    QString copy;    /**< The action that copies address. */
    QString address; /**< address(); empty: no such action. */
    QString close;   /**< The action that ends the app (AppExit.kt). */
    QString off;     /**< The one that switches the server off; empty: none. */
  };
  std::unique_ptr<const NotificationTexts> notificationTexts() const;
  /** BridgeService.kt's method with texts; waits for Android. */
  template <typename T>
  static T tell(const char* method, const char* signature,
                const NotificationTexts& texts);
#endif

  BridgeApp* app_;
  const std::optional<quint16> test_port_;
  Listener script_; /**< The userscript's. */
  Listener debug_;  /**< The debug bridge's. */
  QString error_;
  QString debug_error_;
  QString status_;
  QString event_;         /**< The last request's (bridge.mts's BridgeEvent). */
  qint64 contact_ms_ = 0; /**< When it came, since the epoch; 0 before any. */
  /**
   * A request since listen() got past the token, and none was refused
   * after it: the notification stops showing the token.
   */
  bool authorized_ = false;
  QTimer notify_timer_; /**< The next push, while one is due. */
  QElapsedTimer last_push_;
  /** The tile in the quick settings, lit while the script's listens. */
  owl::android::app::BridgeTile tile_;
  /** It was tapped: the service may start from the background. */
  bool from_tile_ = false;
  /** It opened the app, which goes back once the service runs. */
  bool opened_by_tile_ = false;
  /** Asked of Android, and not refused as far as it has said. */
  bool service_on_ = false;
  /**
   * The service's calls, in order: each is another process's to answer, and
   * the app coming back to the front made one on the GUI thread. Last:
   * destroyed first.
   */
  owl::async::Errand service_errand_{"bridge-service"};
};

}  // namespace owl::connection::bridge

#endif  // BRIDGESERVER_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef BRIDGESERVER_H
#define BRIDGESERVER_H

#include <owl/async/errand.h>
#include <qqmlregistration.h>

#include <QElapsedTimer>
#include <QJSValue>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <QtGlobal>
#include <cstdint>
#include <memory>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

#include "bridgetile.h"
#include "serveraddresses.h"

class QJSEngine;
class QTcpServer;
class QTcpSocket;

namespace owl::connection::bridge {

/**
 * What the protocol (src/ts/bridge.mts) asks of the app: src/ts/app.d.ts's
 * BridgeApp, one Q_INVOKABLE each, called from JavaScript on the GUI thread.
 * ScriptBridge's answers from the managers; the tests stand in their own.
 */
class BridgeApp : public QObject {
  Q_OBJECT
  /**
   * The debug app's DebugBridge, while the debug bridge is on: the
   * protocol's `/debug/…` (src/ts/debug.mts). Null otherwise: 404.
   */
  Q_PROPERTY(QObject* debug READ debug NOTIFY debugChanged FINAL)

 public:
  using QObject::QObject;

  /** The app's version name. */
  Q_INVOKABLE virtual QString version() const = 0;
  /**
   * Queues a download of url (an http(s) link, checked), referer and title
   * empty for none. postUrl is the image board's post the file is and
   * postJson what gallery-dl would write of it, both empty for none. Its id
   * (> 0, valid while the app runs), or 0 if it couldn't be queued.
   */
  Q_INVOKABLE virtual int queueDownload(const QString& url,
                                        const QString& referer,
                                        const QString& title, bool reduce,
                                        const QString& postUrl,
                                        const QString& postJson) = 0;
  /**
   * A BridgeDownloadState object, made with qjsEngine(this); null for an id
   * the app doesn't know (or no longer lists).
   */
  Q_INVOKABLE virtual QJSValue downloadState(int id) const = 0;
  /**
   * Keeps a board's login for the app's own requests (POST /v1/login):
   * site is its host, apiKey and cookie empty to keep what the app has.
   * What it kept: 1 the key, 2 the cookie, 3 both, 0 neither (an app
   * without logins keeps none).
   */
  Q_INVOKABLE virtual int saveLogin(const QString& /*site*/,
                                    const QString& /*apiKey*/,
                                    const QString& /*cookie*/) {
    return 0;
  }
  /**
   * What the app knows of a board's post (POST /v1/known): site is its
   * host, id its number. "saved" (a file of it is kept), "queued" (its
   * download is under way), "failed" (its download failed) or "none" (an
   * app without downloads knows none). md5 is the file's, lowercase, or
   * empty: a file kept under any post is "saved" too.
   */
  Q_INVOKABLE virtual QString knownPost(const QString& /*site*/,
                                        const QString& /*id*/,
                                        const QString& /*md5*/) {
    return QStringLiteral("none");
  }
  /**
   * Stops a download the script asked for (POST /v1/cancel), by the id
   * /v1/download gave it: true if it was under way and now stopped.
   */
  Q_INVOKABLE virtual bool cancelDownload(int /*id*/) { return false; }
  /**
   * Writes one line of the script's log (POST /v1/log) to the app's log,
   * under owl.bridge.ibh.script: time in ms since 1970 (the script's
   * clock, shown at the line's start: the lines come in batches), level
   * debug, info, warn or error. Every app has it: the log is the app's own.
   */
  Q_INVOKABLE void scriptLog(double time, const QString& level,
                             const QString& text) const;

  /**
   * Not the protocol's. Whether the calls above can be answered at all: the
   * protocol replies 500 otherwise.
   */
  virtual bool ready() const { return true; }
  /**
   * The downloads the script asked for that are still under way, for the
   * notification.
   */
  virtual int underWay() const { return 0; }
  virtual QObject* debug() const { return nullptr; }

 signals:
  void debugChanged();
};

/**
 * Image Board Helper's server (the user's userscript, root CLAUDE.md): an
 * HTTP server on the phone alone (OWL_BRIDGE_HOST), while the settings
 * switch it on (Preferences::scriptBridge). This is the transport; the
 * protocol is src/ts/bridge.mts, run in a QJSEngine of its own from the
 * resources (OWL_BRIDGE_PROTOCOL, tsc's output). Per connection it hands the
 * bytes over as they come, writes back what the protocol answers and closes; a
 * connection gets a few seconds however far it got. On Android a foreground
 * service (BridgeService.kt) with an ongoing notification keeps the app alive
 * in the background, so the port answers while the user is in Firefox; the
 * notification says what the last request did and when, and the token until
 * a request gets past it, and its actions open Firefox and close the app.
 *
 * The debug app's debug bridge (/debug/…, DebugBridge) is a second listener
 * of the same server, on a port and with a token of its own
 * (setDebugOverride()), whatever the settings say of the script's (the user,
 * 2026-12-08): the script's stays on kPort in every app. Each listener
 * answers its own routes alone (bridge.mts's routeOn()), so the script's
 * token, which the notification shows, never reaches /debug/…. The service
 * runs while either listens.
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
  /** The host it listens on, OWL_BRIDGE_HOST: the settings show it. */
  Q_PROPERTY(QString host READ host CONSTANT FINAL)
  Q_PROPERTY(int port READ port NOTIFY stateChanged FINAL)
  /**
   * The notification's text: what the last request did, and the downloads
   * under way.
   */
  Q_PROPERTY(QString status READ status NOTIFY statusChanged FINAL)

 public:
  /** The script's server, the userscript's: the same in every app. */
  static constexpr quint16 kPort = OWL_BRIDGE_PORT;
  /**
   * The debug bridge's, apart from the script's: the .reldebug app's apart
   * from the .debug app's too (CMakeLists.txt says which app it is), so the
   * three apps run side by side.
   */
#ifdef OWL_RELDEBUG_APP
  static constexpr quint16 kDebugPort = OWL_RELDEBUG_BRIDGE_PORT;
#elif defined(OWL_RELEASE_APP)
  static constexpr quint16 kDebugPort = OWL_RELEASE_BRIDGE_PORT;
#else
  static constexpr quint16 kDebugPort = OWL_DEBUG_BRIDGE_PORT;
#endif
  /** A debug token shorter than this switches nothing on. */
  static constexpr int kMinDebugToken = 16;

  /**
   * The debug bridge (main.cpp, before the QML; the tests): while set with
   * a token of kMinDebugToken or more, every server's debug listener answers
   * /debug/… on port (0: any free one) with that token, whatever the
   * settings say of the script's server, which keeps its own port and token.
   * An empty or short token clears it.
   */
  static void setDebugOverride(quint16 port, const QString& token);
  static bool debugOverride();

  /**
   * app answers the protocol's calls, and outlives this. port 0 takes any
   * free one (the tests).
   */
  explicit BridgeServer(BridgeApp* app, QObject* parent = nullptr,
                        quint16 port = kPort);
  ~BridgeServer() override;
  BridgeServer(const BridgeServer&) = delete;
  BridgeServer& operator=(const BridgeServer&) = delete;

  bool listening() const { return server_ != nullptr; }
  QString error() const { return error_; }
  QString host() const { return QStringLiteral(OWL_BRIDGE_HOST); }
  /** The script's server's port (the settings show it). */
  int port() const;
  /**
   * The debug listener's port while it listens (the one it took for 0),
   * else the one it would take.
   */
  int debugPort() const;
  QString status() const { return status_; }
  /**
   * The notification's text: the status, and the token while no request
   * since the server started got past it (the user, 2026-12-07: "o número
   * do token caso não estiver conectado"): none yet, the last one refused,
   * or a New token the script doesn't know. Never the debug bridge's token.
   */
  QString notificationText() const;

 signals:
  void stateChanged();
  void statusChanged();

 private:
  /**
   * Listens or stops as the settings say, and starts the service while the
   * app is on screen; again each time the app comes back to the screen (a
   * port taken before may be free now).
   */
  void update();
  /**
   * Loads the protocol the first time; false, with the error set, if it
   * can't be.
   */
  bool loadProtocol();
  /** Which listener a request came to: bridge.mts's Surface. */
  enum class Surface : std::uint8_t {
    kScript, /**< The script's server: /v1/…, the settings' token. */
    kDebug,  /**< The debug bridge: /debug/…, its own token. */
  };

  /** The script's server, on wanted_port_. */
  void listen();
  void close();
  /** The debug bridge's listener, on the override's port. */
  void listenDebug();
  void closeDebug();
  void accept(Surface surface);
  void serve(QTcpSocket* socket, Surface surface);
  /** The app's log on socket from now on, its lines after since first. */
  void stream(QTcpSocket* socket, qint64 since);
  /** The system report name on socket once the shell gave it, then its end. */
  void report(QTcpSocket* socket, const QString& name);
  /** The protocol's export name called with args. */
  QJSValue call(const QString& name, const QJSValueList& args) const;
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
#ifdef Q_OS_ANDROID
  /** What BridgeService.kt's start() and update() show. */
  struct NotificationTexts {
    QString title;
    QString text; /**< notificationText(). */
    qint64 contact_ms = 0;
    QString open;  /**< The action that opens Firefox. */
    QString close; /**< The action that ends the app (AppExit.kt). */
  };
  std::unique_ptr<const NotificationTexts> notificationTexts() const;
  /** BridgeService.kt's method with texts; waits for Android. */
  template <typename T>
  static T tell(const char* method, const char* signature,
                const NotificationTexts& texts);
#endif

  BridgeApp* app_;
  const quint16 wanted_port_;
  /**
   * Made on the first listen and kept until this goes: the sockets' parsers
   * are its values. Declared before them, so it goes after them.
   */
  std::unique_ptr<QJSEngine> engine_;
  QJSValue protocol_;            /**< bridge.mjs's exports. */
  QJSValue app_value_;           /**< app_, as JavaScript sees it. */
  QTcpServer* server_ = nullptr; /**< The script's, while it listens. */
  int connections_ = 0;          /**< Its sockets open. */
  /** The debug bridge's, while it listens. */
  QTcpServer* debug_server_ = nullptr;
  int debug_connections_ = 0; /**< Its sockets open. */
  QThreadPool reports_;       /**< One system report at a time. */
  QString error_;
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

// SPDX-License-Identifier: BSD-3-Clause

#ifndef BRIDGEAPP_H
#define BRIDGEAPP_H

#include <QObject>
#include <QString>
#include <optional>

namespace owl::connection::bridge {

/** A download as the script follows it: the contract's AppDownloadState. */
struct BridgeDownload {
  /** Its conversion to 1080p. */
  struct Conversion {
    QString status;
    double progress = -1;
  };
  QString status;
  double progress = 0;
  QString file;  /**< Once done. */
  QString error; /**< Once failed. */
  std::optional<Conversion> reduce;
};

/**
 * What the protocol (src/ts/bridge.mts) asks of the app. ScriptBridge's
 * answers from the managers; the tests stand in their own. On the GUI thread,
 * where the managers live: the server's thread asks through an AppLine
 * (ProtocolApp).
 */
class BridgeApp : public QObject {
  Q_OBJECT

 public:
  using QObject::QObject;

  /**
   * The debug app's DebugBridge, while the debug bridge is on: the
   * protocol's `/debug/…` (src/ts/debug.mts), whose invokables are called by
   * name. Null otherwise: 404.
   */
  virtual QObject* debug() const { return nullptr; }
  /** The app's version name; the same while it runs. */
  virtual QString version() const = 0;
  /**
   * Queues a download of url (an http(s) link, checked), referer and title
   * empty for none. postUrl is the image board's post the file is and
   * postJson what gallery-dl would write of it, both empty for none. Its id
   * (> 0, valid while the app runs), or 0 if it couldn't be queued.
   */
  virtual int queueDownload(const QString& url, const QString& referer,
                            const QString& title, bool reduce,
                            const QString& postUrl,
                            const QString& postJson) = 0;
  /** None for an id the app doesn't know (or no longer lists). */
  virtual std::optional<BridgeDownload> downloadState(int id) const = 0;
  /**
   * Keeps a board's login for the app's own requests (POST /v1/login):
   * site is its host, apiKey and cookie empty to keep what the app has.
   * What it kept: 1 the key, 2 the cookie, 3 both, 0 neither (an app
   * without logins keeps none).
   */
  virtual int saveLogin(const QString& /*site*/, const QString& /*apiKey*/,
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
  virtual QString knownPost(const QString& /*site*/, const QString& /*id*/,
                            const QString& /*md5*/) {
    return QStringLiteral("none");
  }
  /**
   * Stops a download the script asked for (POST /v1/cancel), by the id
   * /v1/download gave it: true if it was under way and now stopped.
   */
  virtual bool cancelDownload(int /*id*/) { return false; }
  /**
   * Writes one line of the script's log (POST /v1/log) to the app's log,
   * under owl.bridge.ibh.script: time in ms since 1970 (the script's
   * clock, shown at the line's start: the lines come in batches), level
   * debug, info, warn or error. Every app has it: the log is the app's own.
   */
  void scriptLog(double time, const QString& level, const QString& text) const;

  /**
   * Whether the calls above can be answered at all: the protocol replies
   * 500 otherwise. Once they can, they always can.
   */
  virtual bool ready() const { return true; }
  /**
   * The downloads the script asked for that are still under way, for the
   * notification.
   */
  virtual int underWay() const { return 0; }
};

}  // namespace owl::connection::bridge

#endif  // BRIDGEAPP_H

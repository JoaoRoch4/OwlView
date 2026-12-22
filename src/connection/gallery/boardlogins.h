// SPDX-License-Identifier: BSD-3-Clause

#ifndef BOARDLOGINS_H
#define BOARDLOGINS_H

#include <qqmlregistration.h>

#include <QHash>
#include <QObject>
#include <QString>
#include <QtQmlIntegration>
#include <optional>
#include <utility>

#include "gallerydl.h"
#include "statefile.h"
#include "threadsafety.h"

namespace owl::connection::gallery {

/**
 * rule34's "&api_key=…&user_id=…" line, as its options page shows it (the
 * script's own test, src/thumbs/marks.ts): the key and the user id.
 */
std::optional<std::pair<QString, QString>> parseApiKeyLine(const QString& text);
/**
 * A login's Cookie header, "user_id=…; pass_hash=…" (with "Cookie:" or not);
 * none without both.
 */
std::optional<QString> parseCookieHeader(const QString& text);

/**
 * What the user gave the app for each image board: rule34's API key and its
 * login cookie, from the script, pasted in Settings or taken from the
 * browser login (the user's request, 2026-11-25). Kept in boards.json
 * (StateFile, readable by its owner only), never in downloads.json, the log
 * or a command line; gallery-dl gets them through files of its run.
 */
class BoardLogins : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Made by main()")

 public:
  explicit BoardLogins(QObject* parent = nullptr);
  ~BoardLogins() override;

  /** The one made last (main()'s); null when none is alive. */
  static BoardLogins* instance();

  /**
   * site is the board's host ("rule34.xxx"). False, and the old value kept,
   * when the text isn't one.
   */
  Q_INVOKABLE bool setApiKey(const QString& site, const QString& line);
  Q_INVOKABLE bool setCookie(const QString& site, const QString& text);
  Q_INVOKABLE void clearApiKey(const QString& site);
  Q_INVOKABLE void clearCookie(const QString& site);
  Q_INVOKABLE bool hasApiKey(const QString& site) const;
  Q_INVOKABLE bool hasCookie(const QString& site) const;
  /** For a download's thread. */
  BoardLogin loginFor(const QString& site) const;

 signals:
  void changed();

 private:
  owl::core::StateFile state_;
  mutable owl::core::Mutex mutex_{
      "the logins"}; /**< logins_ is read from download threads. */
  QHash<QString, BoardLogin> logins_; /**< By the board's host. */
};

}  // namespace owl::connection::gallery

#endif  // BOARDLOGINS_H

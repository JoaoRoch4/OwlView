// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_CORE_COMMANDS_APPCOMMANDS_H
#define OWL_CORE_COMMANDS_APPCOMMANDS_H

#include <qqmlregistration.h>

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QString>
#include <QStringList>
#include <optional>

namespace owl::core::commands {

/** A typed command: its name and its arguments. */
struct Parsed {
  QString name;     /**< The first word. */
  QJsonObject args; /**< `key=value` words; other words joined as "value". */
};

/**
 * Splits a typed line into a command. The first word is the name; a
 * `key=value` word is an argument (only the first `=` splits); a quoted
 * value or word keeps its spaces; the words without `=` join, by one space,
 * as the argument "value". An empty line or an unclosed quote is none.
 */
[[nodiscard]] std::optional<Parsed> parseLine(const QString& line);

/**
 * The app's commands, one table for the log window's command box and the
 * agents' server (the user, 2026-12-14: "Com uma caixa para digitar
 * comandos", "Em todos"): in all three apps. Each command and its reply
 * reach the log, in owl.command.
 */
class AppCommands : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY
                 windowChanged FINAL)
  Q_PROPERTY(QObject* playerSession READ playerSession WRITE setPlayerSession
                 NOTIFY playerSessionChanged FINAL)
  Q_PROPERTY(QObject* mediaLists READ mediaLists WRITE setMediaLists NOTIFY
                 mediaListsChanged FINAL)

 public:
  explicit AppCommands(QObject* parent = nullptr);

  QQuickWindow* window() const { return window_; }
  void setWindow(QQuickWindow* window);
  QObject* playerSession() const { return session_; }
  void setPlayerSession(QObject* session);
  QObject* mediaLists() const { return lists_; }
  void setMediaLists(QObject* lists);

  /**
   * Runs a typed line (the command box). The reply for a person: the
   * command's text, "done", or "error: " and why.
   */
  Q_INVOKABLE QString run(const QString& line);

  /**
   * Runs a command by name with JSON arguments (the agents' server). The
   * reply as JSON: `{"done":true}` (with "text" when the command has some)
   * or `{"error":"…"}`.
   */
  QString run(const QString& name, const QJsonObject& args);

  /** Every command's name, in the table's order. */
  Q_INVOKABLE QStringList names() const;

  /** The names that start with prefix (any case), for the box's hints. */
  Q_INVOKABLE QStringList complete(const QString& prefix) const;

  /** What a command answers: whether it worked, and the text. */
  struct Reply {
    bool ok = true;
    QString text; /**< Empty: "done". */
  };

 signals:
  void windowChanged();
  void playerSessionChanged();
  void mediaListsChanged();
  /** The home screen, on a tab when tab isn't empty. */
  void homeRequested(const QString& tab);
  /** A drawer: playlist, browser, settings; empty closes them. */
  void drawerRequested(const QString& which);
  /** Every thumbnail missing made now (ThumbCache), or that ended. */
  void thumbCacheRequested(bool stop);
  /** The log window empties its list. */
  void clearRequested();
  /** The log window shows only the lines with text; empty shows all. */
  void filterRequested(const QString& text);

 private:
  Reply call(const QString& name, const QJsonObject& args);

  QPointer<QQuickWindow> window_;
  QPointer<QObject> session_;
  QPointer<QObject> lists_;
};

}  // namespace owl::core::commands

#endif  // OWL_CORE_COMMANDS_APPCOMMANDS_H

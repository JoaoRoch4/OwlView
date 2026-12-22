// SPDX-License-Identifier: BSD-3-Clause

#ifndef DEBUGBRIDGE_H
#define DEBUGBRIDGE_H

#include <qqmlregistration.h>

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQuickWindow>
#include <QString>

#include "appcommands.h"

namespace owl::connection::bridge {

/**
 * The debug app's side of the debug bridge (`/debug/…` on the app's server,
 * docs/superpowers/specs/2026-11-18-ponte-de-debug-design.md): the app's
 * state, its log and the items on screen read, and the app driven by its own
 * commands or by taps, holds and drags at scene coordinates. Each answer is
 * JSON text (src/ts/app.d.ts's DebugApp): the protocol runs in an engine of
 * its own, and a JavaScript value doesn't cross engines. Main.qml makes one
 * and binds what only it knows (the window, the session, the lists, what is
 * on screen); ScriptBridge hands it to the protocol.
 *
 * In every app since 2026-12-14 (the user: "Coloca o server de debug em
 * todas as versões"): it answers only while --debug-bridge switched its
 * listener on (DevOptions).
 */
class DebugBridge : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY
                 windowChanged FINAL)
  /**
   * PlayerSession and MediaLists, reached by name (playOutside, showTab):
   * the tests' stub PlayerSession has neither. Not "session" and "lists":
   * Main.qml's ids are those, and a binding there would read the property.
   */
  Q_PROPERTY(QObject* playerSession READ playerSession WRITE setPlayerSession
                 NOTIFY playerSessionChanged FINAL)
  Q_PROPERTY(QObject* mediaLists READ mediaLists WRITE setMediaLists NOTIFY
                 mediaListsChanged FINAL)
  /** What is on screen, as Main.qml knows it. */
  /** The app's commands, which command() runs. */
  Q_PROPERTY(owl::core::commands::AppCommands* commands READ commands WRITE
                 setCommands NOTIFY commandsChanged FINAL)
  Q_PROPERTY(bool homeShown READ homeShown WRITE setHomeShown NOTIFY
                 screenChanged FINAL)
  Q_PROPERTY(
      QString homeTab READ homeTab WRITE setHomeTab NOTIFY screenChanged FINAL)
  /** "", "playlist", "browser" or "settings". */
  Q_PROPERTY(
      QString drawer READ drawer WRITE setDrawer NOTIFY screenChanged FINAL)

 public:
  explicit DebugBridge(QObject* parent = nullptr);
  ~DebugBridge() override;
  DebugBridge(const DebugBridge&) = delete;
  DebugBridge& operator=(const DebugBridge&) = delete;

  /** Built with the bridge (the debug app); false in the release app. */
  static bool available();

  QQuickWindow* window() const { return window_; }
  void setWindow(QQuickWindow* window);
  QObject* playerSession() const { return session_; }
  void setPlayerSession(QObject* session);
  QObject* mediaLists() const { return lists_; }
  void setMediaLists(QObject* lists);
  owl::core::commands::AppCommands* commands() const { return commands_; }
  void setCommands(owl::core::commands::AppCommands* commands);
  bool homeShown() const { return home_shown_; }
  void setHomeShown(bool shown);
  QString homeTab() const { return home_tab_; }
  void setHomeTab(const QString& tab);
  QString drawer() const { return drawer_; }
  void setDrawer(const QString& drawer);

  /** {thumbs, memory, screen}. */
  Q_INVOKABLE QString state() const;
  /** {lines: [{seq, time, text}], last}: the log's lines after since. */
  Q_INVOKABLE QString log(double since) const;
  /**
   * {items: [{type, objectName, name, text, x, y, w, h, depth}], truncated},
   * or {hidden: true}.
   */
  Q_INVOKABLE QString tree() const;
  /**
   * kind "tap", "hold" or "drag", from (x1, y1) to (x2, y2) in ms: started,
   * {endsInMs}; {busy: true} while one runs; {hidden: true}.
   */
  Q_INVOKABLE QString gesture(const QString& kind, double x1, double y1,
                              double x2, double y2, int ms);
  /**
   * {x, y}: the center of the first visible item named so; {missing: true};
   * {hidden: true}.
   */
  Q_INVOKABLE QString find(const QString& objectName) const;
  /**
   * A command of the app's (AppCommands: help lists them), its args a JSON
   * object's text: {done: true} (with text), or {error}.
   */
  Q_INVOKABLE QString command(const QString& name, const QString& args);
  /** Why there is no system report now (systemreports.h); empty if none. */
  Q_INVOKABLE QString systemMissing() const;

  /** Gestures and their steps, in ms. */
  static constexpr int kTapMs = 30;
  static constexpr int kStepMs = 16;
  static constexpr int kMaxItems = 2000;

 signals:
  void windowChanged();
  void playerSessionChanged();
  void mediaListsChanged();
  void screenChanged();
  void commandsChanged();

 private:
  bool onScreen() const;
  void send(int type, QPointF point, bool down);

  QPointer<QQuickWindow> window_;
  QPointer<QObject> session_;
  QPointer<QObject> lists_;
  QPointer<owl::core::commands::AppCommands> commands_;
  bool home_shown_ = false;
  QString home_tab_;
  QString drawer_;
  bool busy_ = false;  /**< A gesture under way. */
  int generation_ = 0; /**< Bumped per gesture: an old one's steps stop. */
};

}  // namespace owl::connection::bridge

#endif  // DEBUGBRIDGE_H

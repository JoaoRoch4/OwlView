// SPDX-License-Identifier: BSD-3-Clause

#ifndef BACKSTACK_H
#define BACKSTACK_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>

namespace owl::presentation::ui {

/**
 * Where the app is, for Back (backPlace): the screen underneath (Home, on
 * one of its tabs, or the player) and the panel over it ("playlist",
 * "files", "settings"; empty for none) with that panel's tab. The info
 * window is a popup, which Back closes by itself.
 */
struct BackPlace {
  Q_GADGET
  QML_VALUE_TYPE(backPlace)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(bool player MEMBER player FINAL)
  Q_PROPERTY(QString home MEMBER home FINAL)
  Q_PROPERTY(QString panel MEMBER panel FINAL)
  Q_PROPERTY(QString tab MEMBER tab FINAL)

 public:
  bool player = false; /**< The player underneath, else Home. */
  QString home;        /**< Home's tab, under no player. */
  QString panel;
  QString tab;

  /** Home with nothing over it: where Back ends. */
  bool root() const { return !player && panel.isEmpty(); }
  /** The same screen and panel, whatever the panel's tab. */
  bool sameScreen(const BackPlace& other) const {
    return player == other.player && panel == other.panel &&
           (player || home == other.home);
  }

  friend bool operator==(const BackPlace&, const BackPlace&) = default;
};

/**
 * Android's Back as a way back through what the user did (the user's request
 * of 2026-11-23: "refaz a ação anterior tipo reabre uma gaveta…, se estiver
 * já na home sai do app"): the places the app went through since Home. UiMain
 * reports each place it reaches (visit()); Back takes the one before
 * (back()), which UiMain shows again: a drawer reopens on its tab, the
 * player comes back, Home at last. Reaching Home with nothing over it starts
 * over. Reaching a place already in the history goes back to it there
 * instead of adding it again, so closing a drawer by hand, or playing a video
 * from a drawer over the player, never makes Back reopen what was just left,
 * and the history never loops. Another tab of the same panel only updates
 * the top: Back doesn't step through a drawer's tabs.
 */
class BackStack : public QObject {
  Q_OBJECT
  QML_ELEMENT
  /** Places before the current one (0 at Home). */
  Q_PROPERTY(int depth READ depth NOTIFY changed FINAL)

 public:
  /** Bounds the history (the oldest steps go first). */
  static constexpr int kMaxPlaces = 32;

  using QObject::QObject;

  int depth() const {
    return places_.isEmpty() ? 0 : static_cast<int>(places_.size()) - 1;
  }

  /** The app is now at place. */
  void visit(const BackPlace& place);
  /**
   * visit(), as QML reports it: the player underneath or Home's tab, and
   * the panel over it with its tab.
   */
  Q_INVOKABLE void reach(bool player, const QString& home, const QString& panel,
                         const QString& tab);
  /**
   * The place before the current one, now current; Home (on the tab it was
   * left at) when there is none.
   */
  Q_INVOKABLE owl::presentation::ui::BackPlace back();

  const QList<BackPlace>& places() const { return places_; }

 signals:
  void changed();

 private:
  QList<BackPlace> places_; /**< The current place last. */
};

}  // namespace owl::presentation::ui

#endif  // BACKSTACK_H

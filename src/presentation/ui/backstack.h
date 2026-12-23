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
 * "files", "settings"; empty for none) with that panel's tab. On Home, also
 * the folder open in Folders, the search with its text, and how far its list
 * was scrolled (the user's request of 2026-12-16: "voltar no mosaico naquela
 * foto ainda, na posição daquela foto"). The info window is a popup, which
 * Back closes by itself.
 */
struct BackPlace {
  Q_GADGET
  QML_VALUE_TYPE(backPlace)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(bool player MEMBER player FINAL)
  Q_PROPERTY(QString home MEMBER home FINAL)
  Q_PROPERTY(QString folder MEMBER folder FINAL)
  Q_PROPERTY(bool searching MEMBER searching FINAL)
  Q_PROPERTY(QString search MEMBER search FINAL)
  Q_PROPERTY(qreal scroll MEMBER scroll FINAL)
  Q_PROPERTY(QString panel MEMBER panel FINAL)
  Q_PROPERTY(QString tab MEMBER tab FINAL)

 public:
  bool player = false;    /**< The player underneath, else Home. */
  QString home;           /**< Home's tab, under no player. */
  QString folder;         /**< The folder open in Folders (its URL), or none. */
  bool searching = false; /**< Home's search open. */
  QString search;         /**< Its text. */
  qreal scroll = 0;       /**< Home's list, from its top. */
  QString panel;
  QString tab;

  /** Home's first tab, For you. */
  static constexpr QLatin1StringView kRootTab{"foryou"};

  /**
   * For you with nothing open over it or in it: where Back ends and lets the
   * app go (the user, 2026-12-16: "com exceção da home").
   */
  bool root() const {
    return !player && panel.isEmpty() && folder.isEmpty() && !searching &&
           (home.isEmpty() || home == kRootTab);
  }
  /**
   * The same screen and panel, whatever the panel's tab, the search's text
   * or the scroll.
   */
  bool sameScreen(const BackPlace& other) const {
    return player == other.player && panel == other.panel &&
           (player || (home == other.home && folder == other.folder &&
                       searching == other.searching));
  }
  /** Home on show with this list: the tab, folder and search alike. */
  bool sameList(const QString& otherHome, const QString& otherFolder,
                bool otherSearching) const {
    return !player && home == otherHome && folder == otherFolder &&
           searching == otherSearching;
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
  /**
   * For you with nothing before it: Back there lets the app go to the
   * background.
   */
  Q_PROPERTY(bool atRoot READ atRoot NOTIFY changed FINAL)

 public:
  /** Bounds the history (the oldest steps go first). */
  static constexpr int kMaxPlaces = 32;

  using QObject::QObject;

  int depth() const {
    return places_.isEmpty() ? 0 : static_cast<int>(places_.size()) - 1;
  }

  bool atRoot() const {
    return places_.isEmpty() || (places_.size() == 1 && places_.first().root());
  }

  /** The app is now at place. */
  void visit(const BackPlace& place);
  /**
   * visit(), as QML reports it: the player underneath, or Home's tab with
   * its folder, search and scroll; and the panel over it with its tab.
   */
  Q_INVOKABLE void reach(bool player, const QString& home,
                         const QString& folder, bool searching,
                         const QString& search, qreal scroll,
                         const QString& panel, const QString& tab);
  /**
   * Home's list scrolled to scroll: kept in the current place when it is
   * that list (home, folder and searching alike), else nothing.
   */
  Q_INVOKABLE void keepScroll(const QString& home, const QString& folder,
                              bool searching, qreal scroll);
  /**
   * The place before the current one, now current; For you when there is
   * none.
   */
  Q_INVOKABLE owl::presentation::ui::BackPlace back();
  /**
   * The X that closes the video: the last place before the player (where
   * the video came from), now current; For you when there is none.
   */
  Q_INVOKABLE owl::presentation::ui::BackPlace leavePlayer();

  const QList<BackPlace>& places() const { return places_; }

 signals:
  void changed();
  /**
   * A step forward: a place the history didn't have, after another. Not
   * another tab of the same panel.
   */
  void advanced();
  /**
   * A place before the current one, by Back, by the video's X or by hand (a
   * drawer closed): once, however often the place is reported after it.
   */
  void wentBack();

 private:
  /** For you, where Back ends, now the only place. */
  BackPlace startOver();

  QList<BackPlace> places_; /**< The current place last. */
};

}  // namespace owl::presentation::ui

#endif  // BACKSTACK_H

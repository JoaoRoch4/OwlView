// SPDX-License-Identifier: BSD-3-Clause

#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include "backstack.h"

namespace {

owl::presentation::ui::BackPlace home(
    const QString& tab = QStringLiteral("foryou")) {
  owl::presentation::ui::BackPlace place;
  place.home = tab;
  return place;
}

owl::presentation::ui::BackPlace player() {
  owl::presentation::ui::BackPlace place;
  place.player = true;
  return place;
}

// Home's Folders tab with folder open, scrolled to scroll.
owl::presentation::ui::BackPlace folder(const QString& url, qreal scroll = 0) {
  owl::presentation::ui::BackPlace place = home(QStringLiteral("folders"));
  place.folder = url;
  place.scroll = scroll;
  return place;
}

// Home searching for text on tab.
owl::presentation::ui::BackPlace search(
    const QString& text, const QString& tab = QStringLiteral("foryou")) {
  owl::presentation::ui::BackPlace place = home(tab);
  place.searching = true;
  place.search = text;
  return place;
}

// panel over under, on tab.
owl::presentation::ui::BackPlace over(owl::presentation::ui::BackPlace under,
                                      const QString& panel,
                                      const QString& tab = QString()) {
  under.panel = panel;
  under.tab = tab;
  return under;
}

}  // namespace

// Back as a way back through what the user did (the user's request of
// 2026-11-23): a drawer reopens, the player comes back, Home at last.
class TestBackStack : public QObject {
  Q_OBJECT

 private slots:
  // Home, a drawer, a video from it: Back reopens the drawer on its tab,
  // then Home.
  void backReopensTheDrawerAVideoCameFrom() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(over(home(), QStringLiteral("playlist"), QStringLiteral("3")));
    stack.visit(player());
    QCOMPARE(stack.depth(), 2);
    QCOMPARE(stack.back(),
             over(home(), QStringLiteral("playlist"), QStringLiteral("3")));
    QCOMPARE(stack.back(), home());
    QCOMPARE(stack.depth(), 0);
  }

  // For you with nothing over it starts over: Back there lets the app go.
  void forYouStartsOver() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(player());
    stack.visit(over(player(), QStringLiteral("files")));
    stack.visit(home());
    QCOMPARE(stack.depth(), 0);
    QVERIFY(stack.atRoot());
  }

  // Another tab is a step like any other (the user, 2026-12-16: "de resto
  // ele tem que voltar para onde ele estava").
  void anotherTabIsAStep() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(home(QStringLiteral("folders")));
    QCOMPARE(stack.depth(), 1);
    QVERIFY(!stack.atRoot());
    QCOMPARE(stack.back(), home());
    QVERIFY(stack.atRoot());
  }

  // A video from a folder scrolled down (the user, 2026-12-16: "voltar no
  // mosaico naquela foto ainda, na posição daquela foto"): Back comes to
  // that folder at that place, then to the folders, then For you.
  void aFolderComesBackWhereItWasScrolled() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(home(QStringLiteral("folders")));
    stack.keepScroll(QStringLiteral("folders"), QString(), false, 120);
    stack.visit(folder(QStringLiteral("file:///a")));
    stack.keepScroll(QStringLiteral("folders"), QStringLiteral("file:///a"),
                     false, 640);
    stack.visit(player());
    QCOMPARE(stack.back(), folder(QStringLiteral("file:///a"), 640));
    owl::presentation::ui::BackPlace folders = home(QStringLiteral("folders"));
    folders.scroll = 120;
    QCOMPARE(stack.back(), folders);
    QCOMPARE(stack.back(), home());
  }

  // The scroll goes to the place on show only: another folder's, or a
  // list's under the player, changes nothing.
  void theScrollIsKeptForThePlaceOnShowOnly() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(folder(QStringLiteral("file:///a"), 300));
    stack.keepScroll(QStringLiteral("folders"), QStringLiteral("file:///b"),
                     false, 900);
    stack.keepScroll(QStringLiteral("folders"), QStringLiteral("file:///a"),
                     true, 900);
    QCOMPARE(stack.places().last(), folder(QStringLiteral("file:///a"), 300));
    stack.visit(player());
    stack.keepScroll(QStringLiteral("folders"), QStringLiteral("file:///a"),
                     false, 900);
    QCOMPARE(stack.back(), folder(QStringLiteral("file:///a"), 300));
  }

  // Each folder is a step; the same folder again goes back to it there.
  void foldersAreSteps() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(folder(QStringLiteral("file:///a")));
    stack.visit(folder(QStringLiteral("file:///b")));
    QCOMPARE(stack.depth(), 2);
    stack.visit(folder(QStringLiteral("file:///a"), 50));
    QCOMPARE(stack.depth(), 1);
    QCOMPARE(stack.places().last(), folder(QStringLiteral("file:///a"), 50));
  }

  // A search is a step; typing on only changes its text, and a video from
  // its results comes back to it with that text.
  void aSearchComesBackWithItsText() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(search(QStringLiteral("c")));
    stack.visit(search(QStringLiteral("cats")));
    QCOMPARE(stack.depth(), 1);
    stack.visit(player());
    QCOMPARE(stack.back(), search(QStringLiteral("cats")));
    QCOMPARE(stack.back(), home());
  }

  // reach() as QML reports it: Home's state under no player only.
  void reachTakesHomesStateUnderNoPlayerOnly() {
    owl::presentation::ui::BackStack stack;
    stack.reach(false, QStringLiteral("folders"), QStringLiteral("file:///a"),
                false, QString(), 80, QString(), QString());
    QCOMPARE(stack.places().last(), folder(QStringLiteral("file:///a"), 80));
    stack.reach(true, QStringLiteral("folders"), QStringLiteral("file:///a"),
                true, QStringLiteral("x"), 80, QString(), QString());
    QCOMPARE(stack.places().last(), player());
  }

  // The X (the user, 2026-12-16: "com o X voltando também"): where the
  // video came from, a drawer over it left behind.
  void leavingThePlayerGoesWhereTheVideoCameFrom() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(folder(QStringLiteral("file:///a"), 300));
    stack.visit(player());
    stack.visit(over(player(), QStringLiteral("playlist")));
    QCOMPARE(stack.leavePlayer(), folder(QStringLiteral("file:///a"), 300));
    QCOMPARE(stack.depth(), 1);
  }

  // The X on a video the app was opened on: For you.
  void leavingThePlayerWithNothingBeforeGoesToForYou() {
    owl::presentation::ui::BackStack stack;
    stack.visit(player());
    QCOMPARE(stack.leavePlayer(), home());
    QVERIFY(stack.atRoot());
  }

  // A drawer closed by hand over the player: back at the player, which is
  // in the history already, so Back doesn't reopen the drawer.
  void closingADrawerByHandIsNoStep() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(player());
    stack.visit(over(player(), QStringLiteral("playlist")));
    stack.visit(player());
    QCOMPARE(stack.depth(), 1);
    QCOMPARE(stack.back(), home());
  }

  // Another video from the drawer over the player: the history goes back
  // to the player, never round the same two places.
  void playingFromADrawerOverThePlayerDoesntLoop() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(over(home(), QStringLiteral("files"), QStringLiteral("1")));
    stack.visit(player());
    for (int i = 0; i < 5; ++i) {
      stack.visit(over(player(), QStringLiteral("playlist")));
      stack.visit(player());
    }
    QCOMPARE(stack.depth(), 2);
    QCOMPARE(stack.back(),
             over(home(), QStringLiteral("files"), QStringLiteral("1")));
  }

  // Another tab of the same drawer: the top only, its tab the newest.
  void aDrawersTabsAreOneStep() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(over(home(), QStringLiteral("playlist"), QStringLiteral("0")));
    stack.visit(
        over(home(), QStringLiteral("playlist"), QStringLiteral("history")));
    stack.visit(player());
    QCOMPARE(stack.depth(), 2);
    QCOMPARE(stack.back(), over(home(), QStringLiteral("playlist"),
                                QStringLiteral("history")));
  }

  // The settings opened from a drawer: Back reopens the drawer.
  void oneDrawerAfterAnother() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    stack.visit(over(home(), QStringLiteral("files")));
    stack.visit(over(home(), QStringLiteral("settings")));
    QCOMPARE(stack.back(), over(home(), QStringLiteral("files")));
    QCOMPARE(stack.back(), home());
  }

  // Opened on a video (another app's "Open with"): nothing before it, so
  // Back goes Home.
  void openedOnAVideoBackGoesHome() {
    owl::presentation::ui::BackStack stack;
    stack.visit(player());
    QCOMPARE(stack.depth(), 0);
    QCOMPARE(stack.back(), home());
    QVERIFY(stack.atRoot());
  }

  // Opened on a video and a drawer opened over it before anything else was
  // reported: Back closes the drawer, the player stays.
  void aPanelAloneClosesToItsScreen() {
    owl::presentation::ui::BackStack stack;
    stack.visit(over(player(), QStringLiteral("playlist")));
    QCOMPARE(stack.back(), player());
    QCOMPARE(stack.back(), home());
  }

  // Back at the start of the history, away from For you: For you, where
  // the next Back lets the app go.
  void backWithNothingBeforeGoesToForYou() {
    owl::presentation::ui::BackStack stack;
    stack.visit(folder(QStringLiteral("file:///a")));
    QVERIFY(!stack.atRoot());
    QCOMPARE(stack.back(), home());
    QVERIFY(stack.atRoot());
  }

  // A long way never grows past kMaxPlaces: the oldest steps go.
  void theHistoryIsBounded() {
    owl::presentation::ui::BackStack stack;
    stack.visit(home());
    // Places that never repeat: Home on another tab each time, under a drawer.
    for (int i = 0; i < owl::presentation::ui::BackStack::kMaxPlaces * 2; ++i)
      stack.visit(over(home(QString::number(i)), QStringLiteral("files")));
    QCOMPARE(stack.places().size(),
             owl::presentation::ui::BackStack::kMaxPlaces);
  }

  void changedIsSignalled() {
    owl::presentation::ui::BackStack stack;
    QSignalSpy changed(&stack, &owl::presentation::ui::BackStack::changed);
    stack.visit(home());
    stack.visit(player());
    stack.back();
    QCOMPARE(changed.count(), 3);
  }

  // The navigation's sound (the user, 2026-12-23: "toca ao avançar na
  // navegação"): each new place is a step forward; the start, Back, a place
  // gone back to and another tab of the same panel are not.
  void onlyAStepForwardAdvances() {
    owl::presentation::ui::BackStack stack;
    QSignalSpy advanced(&stack, &owl::presentation::ui::BackStack::advanced);
    stack.visit(player());
    QCOMPARE(advanced.count(), 0);
    stack.visit(home());
    QCOMPARE(advanced.count(), 0);
    stack.visit(folder(QStringLiteral("file:///a")));
    QCOMPARE(advanced.count(), 1);
    stack.visit(
        over(folder(QStringLiteral("file:///a")), QStringLiteral("settings")));
    QCOMPARE(advanced.count(), 2);
    auto tab =
        over(folder(QStringLiteral("file:///a")), QStringLiteral("settings"));
    tab.tab = QStringLiteral("log");
    stack.visit(tab);
    QCOMPARE(advanced.count(), 2);
    // The settings closed by hand.
    stack.visit(folder(QStringLiteral("file:///a")));
    QCOMPARE(advanced.count(), 2);
    stack.visit(player());
    QCOMPARE(advanced.count(), 3);
    // Back, and the place it shows reported again.
    stack.visit(stack.back());
    stack.visit(stack.back());
    QCOMPARE(advanced.count(), 3);
  }

  // The sound of going back ("Esse pra voltar"): once for each step back,
  // whichever way, and none where nothing was left.
  void eachStepBackIsSignalledOnce() {
    owl::presentation::ui::BackStack stack;
    QSignalSpy back(&stack, &owl::presentation::ui::BackStack::wentBack);
    stack.visit(home());
    stack.visit(folder(QStringLiteral("file:///a")));
    stack.visit(player());
    stack.visit(over(player(), QStringLiteral("playlist")));
    QCOMPARE(back.count(), 0);
    // The drawer closed by hand.
    stack.visit(player());
    QCOMPARE(back.count(), 1);
    // The X, then its place reported.
    stack.visit(stack.leavePlayer());
    QCOMPARE(back.count(), 2);
    stack.visit(stack.back());
    QCOMPARE(back.count(), 3);
    // For you: nothing before it.
    stack.back();
    stack.visit(home());
    QCOMPARE(back.count(), 3);
    // For you reached at once from further on.
    stack.visit(folder(QStringLiteral("file:///a")));
    stack.visit(home());
    QCOMPARE(back.count(), 4);
  }

  // The app opened on a video: the X goes to For you, a step back.
  void theFirstVideosXIsAStepBack() {
    owl::presentation::ui::BackStack stack;
    QSignalSpy back(&stack, &owl::presentation::ui::BackStack::wentBack);
    stack.visit(player());
    stack.visit(stack.leavePlayer());
    QCOMPARE(back.count(), 1);
    QVERIFY(stack.atRoot());
  }
};

QTEST_MAIN(TestBackStack)
#include "tst_backstack.moc"

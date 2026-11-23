// SPDX-License-Identifier: BSD-3-Clause

#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include "backstack.h"

namespace {

BackPlace home(const QString& tab = QStringLiteral("foryou")) {
  BackPlace place;
  place.home = tab;
  return place;
}

BackPlace player() {
  BackPlace place;
  place.player = true;
  return place;
}

// panel over under, on tab.
BackPlace over(BackPlace under, const QString& panel,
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
    BackStack stack;
    stack.visit(home());
    stack.visit(over(home(), QStringLiteral("playlist"), QStringLiteral("3")));
    stack.visit(player());
    QCOMPARE(stack.depth(), 2);
    QCOMPARE(stack.back(),
             over(home(), QStringLiteral("playlist"), QStringLiteral("3")));
    QCOMPARE(stack.back(), home());
    QCOMPARE(stack.depth(), 0);
  }

  // Home with nothing over it starts over: the X that closes a video, or a
  // drawer closed back to Home, leaves no way back into them.
  void homeStartsOver() {
    BackStack stack;
    stack.visit(home());
    stack.visit(player());
    stack.visit(over(player(), QStringLiteral("files")));
    stack.visit(home(QStringLiteral("folders")));
    QCOMPARE(stack.depth(), 0);
    QCOMPARE(stack.back(), home(QStringLiteral("folders")));
  }

  // A drawer closed by hand over the player: back at the player, which is
  // in the history already, so Back doesn't reopen the drawer.
  void closingADrawerByHandIsNoStep() {
    BackStack stack;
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
    BackStack stack;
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
    BackStack stack;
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
    BackStack stack;
    stack.visit(home());
    stack.visit(over(home(), QStringLiteral("files")));
    stack.visit(over(home(), QStringLiteral("settings")));
    QCOMPARE(stack.back(), over(home(), QStringLiteral("files")));
    QCOMPARE(stack.back(), home());
  }

  // Opened on a video (another app's "Open with"): nothing before it, so
  // Back goes Home.
  void openedOnAVideoBackGoesHome() {
    BackStack stack;
    stack.visit(player());
    QCOMPARE(stack.depth(), 0);
    QCOMPARE(stack.back(), home(QString()));
    QCOMPARE(stack.depth(), 0);
  }

  // Opened on a video and a drawer opened over it before anything else was
  // reported: Back closes the drawer, the player stays.
  void aPanelAloneClosesToItsScreen() {
    BackStack stack;
    stack.visit(over(player(), QStringLiteral("playlist")));
    QCOMPARE(stack.back(), player());
    QCOMPARE(stack.back(), home(QString()));
  }

  // Back at the start of the history: Home on the tab it was left at.
  void backWithNothingBeforeKeepsHomesTab() {
    BackStack stack;
    stack.visit(home(QStringLiteral("playlists")));
    QCOMPARE(stack.back(), home(QStringLiteral("playlists")));
  }

  // A long way never grows past kMaxPlaces: the oldest steps go.
  void theHistoryIsBounded() {
    BackStack stack;
    stack.visit(home());
    // Places that never repeat: Home on another tab each time, under a drawer.
    for (int i = 0; i < BackStack::kMaxPlaces * 2; ++i)
      stack.visit(over(home(QString::number(i)), QStringLiteral("files")));
    QCOMPARE(stack.places().size(), BackStack::kMaxPlaces);
  }

  void changedIsSignalled() {
    BackStack stack;
    QSignalSpy changed(&stack, &BackStack::changed);
    stack.visit(home());
    stack.visit(player());
    stack.back();
    QCOMPARE(changed.count(), 3);
  }
};

QTEST_MAIN(TestBackStack)
#include "tst_backstack.moc"

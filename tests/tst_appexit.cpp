// SPDX-License-Identifier: BSD-3-Clause

// owl::android::app::closeApp() (src/android/app/appexit.h), what the Image
// Board Helper server's notification's Close asks for. Off Android it quits
// the event loop: main()'s app.exec() returns and its objects go as always,
// which saves the lists. Android's end of the process (AppExit.kt) only the
// phone can show.

#include <QCoreApplication>
#include <QObject>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>

#include "appexit.h"

class TestAppExit : public QObject {
  Q_OBJECT

 private slots:
  // As in main(): the event loop runs, closeApp() comes from inside it, and
  // exec() returns 0 after aboutToQuit.
  void quitsTheEventLoop() {
    QSignalSpy quitting(qApp, &QCoreApplication::aboutToQuit);
    QTimer::singleShot(0, qApp, [] { owl::android::app::closeApp(); });
    QCOMPARE(QCoreApplication::exec(), 0);
    QCOMPARE(quitting.count(), 1);
  }

  // Asked twice in one turn (two taps on Close): still one quit.
  void twiceIsOnce() {
    QSignalSpy quitting(qApp, &QCoreApplication::aboutToQuit);
    QTimer::singleShot(0, qApp, [] {
      owl::android::app::closeApp();
      owl::android::app::closeApp();
    });
    QCOMPARE(QCoreApplication::exec(), 0);
    QCOMPARE(quitting.count(), 1);
  }

  // The file browser's "Restart the app": the same end, the new process is
  // Android's (RestartActivity.kt).
  void restartingQuitsToo() {
    QSignalSpy quitting(qApp, &QCoreApplication::aboutToQuit);
    QTimer::singleShot(0, qApp, [] { owl::android::app::restartApp(); });
    QCOMPARE(QCoreApplication::exec(), 0);
    QCOMPARE(quitting.count(), 1);
  }

  // Off Android there is nothing to register: no crash, no warning needed.
  void registeringOffAndroidDoesNothing() {
    owl::android::app::registerAppExit();
    owl::android::app::registerAppExit();
  }
};

QTEST_MAIN(TestAppExit)
#include "tst_appexit.moc"

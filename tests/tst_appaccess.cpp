// SPDX-License-Identifier: BSD-3-Clause

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QList>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QThread>
#include <algorithm>
#include <atomic>
#include <mutex>
#include <string_view>

#include "appaccess.h"

using owl::android::app::AccessItem;
using owl::android::app::AppAccess;

class TestAppAccess : public QObject {
  Q_OBJECT

 private slots:
  void init() {
    asked = 0;
    grant = true;
    on_gui = false;
  }

  // Every access the user asked for, the gallery's first, each named and
  // explained.
  void listsEveryAccess() {
    const AppAccess access;
    QStringList keys;
    for (const AccessItem& item : access.items()) {
      keys << item.key;
      QVERIFY2(!item.title.isEmpty(), qPrintable(item.key));
      QVERIFY2(!item.detail.isEmpty(), qPrintable(item.key));
    }
    // Battery optimization and the background restriction next: ColorOS
    // stops the app in the background while either is on.
    QCOMPARE(
        keys,
        QStringList(
            {QStringLiteral("media"), QStringLiteral("battery"),
             QStringLiteral("background"), QStringLiteral("allFiles"),
             QStringLiteral("externalStorage"), QStringLiteral("manageMedia"),
             QStringLiteral("writeSettings"), QStringLiteral("usage"),
             QStringLiteral("overlay"), QStringLiteral("pictureInPicture"),
             QStringLiteral("bubbles"), QStringLiteral("liveUpdates"),
             QStringLiteral("wifi"), QStringLiteral("nearby"),
             QStringLiteral("adb"), QStringLiteral("shizuku")}));
  }

  // Off Android every one is held, once the Permissions screen asks, and a
  // request changes nothing.
  void offAndroidAllAreGranted() {
    AppAccess access;
    QSignalSpy changed(&access, &AppAccess::itemsChanged);
    access.setWatched(true);
    QTRY_VERIFY(allGranted(access));
    changed.clear();
    access.request(QStringLiteral("overlay"));
    access.request(QStringLiteral("no-such-access"));
    access.refresh();
    QTest::qWait(50);
    QCOMPARE(changed.count(), 0);  // Nothing changed: no signal.
  }

  // Android is asked only while the Permissions screen is up (the user,
  // 2026-12-23): not at the start, nor when the app comes back.
  void nobodyIsAskedUntilTheScreenIsUp() {
    AppAccess access(&answer, &note);
    comeBack();
    QTest::qWait(50);
    QCOMPARE(asked.load(), 0);
    access.setWatched(true);
    QTRY_VERIFY(allGranted(access));
    QCOMPARE(asked.load(), kAll);
    // Back from a Settings screen: the state may be another.
    grant = false;
    comeBack();
    QTRY_VERIFY(noneGranted(access));
    access.setWatched(false);
    asked = 0;
    comeBack();
    QTest::qWait(50);
    QCOMPARE(asked.load(), 0);
  }

  // A tap's request reaches Android with its key; a key the list doesn't
  // have reaches nobody.
  void onlyAListedAccessIsRequested() {
    requested.clear();
    AppAccess access(&answer, &note);
    access.request(QStringLiteral("bubbles"));
    access.request(QStringLiteral("no-such-access"));
    access.request(QStringLiteral("nearby"));
    QCOMPARE(requested, QStringList({QStringLiteral("bubbles"),
                                     QStringLiteral("nearby")}));
  }

  // An Android that takes its time holds neither the screen nor, when it is
  // Shizuku or the phone's ADB alone, the other answers, each other's too.
  void aSlowAnswerHoldsNobody_data() {
    QTest::addColumn<QString>("slow");
    QTest::newRow("adb") << QStringLiteral("adb");
    QTest::newRow("shizuku") << QStringLiteral("shizuku");
  }
  void aSlowAnswerHoldsNobody() {
    QFETCH(const QString, slow);
    AppAccess access(&answer, &note);
    const std::unique_lock held(slow == QStringLiteral("adb") ? adb : shizuku);
    QElapsedTimer clock;
    clock.start();
    access.setWatched(true);
    QVERIFY(clock.elapsed() < 500);
    const auto others = [&access, &slow] {
      const QList<AccessItem> items = access.items();
      return std::ranges::all_of(items, [&slow](const AccessItem& item) {
        return item.granted == (item.key != slow);
      });
    };
    QTRY_VERIFY(others());
  }

  // What was asked is answered on another thread, every one.
  void theAnswersComeFromAnotherThread() {
    AppAccess access(&answer, &note);
    access.setWatched(true);
    QTRY_VERIFY(allGranted(access));
    QVERIFY(!on_gui);
  }

 private:
  static constexpr int kAll = 16;
  static inline QStringList requested;
  static void note(const QString& key) { requested << key; }
  static inline std::atomic<int> asked = 0;
  static inline std::atomic<bool> grant = true;
  static inline std::atomic<bool> on_gui = false;
  /** Held: that one doesn't answer. */
  static inline std::mutex adb;
  static inline std::mutex shizuku;

  static bool answer(const char* key) {
    if (QThread::currentThread() == qApp->thread()) on_gui = true;
    if (std::string_view(key) == "adb") {
      const std::scoped_lock wait(adb);
    } else if (std::string_view(key) == "shizuku") {
      const std::scoped_lock wait(shizuku);
    }
    ++asked;
    return grant;
  }

  static bool allGranted(const AppAccess& access) {
    const QList<AccessItem> items = access.items();
    return std::ranges::all_of(items, &AccessItem::granted);
  }
  static bool noneGranted(const AppAccess& access) {
    const QList<AccessItem> items = access.items();
    return std::ranges::none_of(items, &AccessItem::granted);
  }
  static void comeBack() {
    emit qGuiApp->applicationStateChanged(Qt::ApplicationInactive);
    emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
  }
};

QTEST_MAIN(TestAppAccess)
#include "tst_appaccess.moc"

// SPDX-License-Identifier: BSD-3-Clause
// The return to the front in the watchdog's eyes (owl-stl's WatchedApp): Qt
// says it with a signal after the event, and what the app hangs on that
// signal could hold the screen with nobody seeing it (2026-12-23, the user:
// "investiga se o Kotlin em si não está agarrando alguma coisa").
#include <owl/async/registry.h>
#include <owl/async/thread.h>
#include <owl/external/qt/async/thread.h>
#include <qpa/qwindowsysteminterface.h>

#include <QEventLoop>
#include <QGuiApplication>
#include <QObject>
#include <QTest>
#include <QTimer>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <stop_token>
#include <thread>

using owl::external::qt::async::LoopWatch;
using owl::external::qt::async::WatchedApp;

namespace {

bool atWork() {
  return std::ranges::any_of(owl::async::threads(), [](const auto& thread) {
    return thread.name == "front" && thread.busy;
  });
}

/**
 * The event loop for a while, blocking between its turns as the app's does;
 * qWait() and QTRY_… only poll, and a loop that polls is always at work.
 */
void turn() {
  QEventLoop loop;
  QTimer::singleShot(200, &loop, &QEventLoop::quit);
  loop.exec();
}

}  // namespace

class TestOwlFront : public QObject {
  Q_OBJECT

 private slots:
  void comingToTheFrontIsWork() {
    const LoopWatch watch("front", std::chrono::seconds(1));
    int fronts = 0;
    bool seen = false;
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
            [&fronts, &seen](Qt::ApplicationState state) {
              if (state != Qt::ApplicationActive) return;
              ++fronts;
              seen = atWork();
            });
    // With the loop asleep, as when the user comes back.
    const auto phone = owl::async::thread<std::jthread>::create("phone", [] {
      for (const Qt::ApplicationState state :
           {Qt::ApplicationInactive, Qt::ApplicationActive}) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        QWindowSystemInterface::handleApplicationStateChanged(state);
      }
    });
    turn();
    QCOMPARE(fronts, 1);
    QVERIFY(seen);
  }

  // It ends with the loop's turn: an app at the front with nothing to do is
  // no work, nor is one that left it, whose loop may sleep for hours.
  void itEndsWithTheTurn() {
    const LoopWatch watch("front", std::chrono::seconds(1));
    for (const Qt::ApplicationState state :
         {Qt::ApplicationActive, Qt::ApplicationSuspended}) {
      QWindowSystemInterface::handleApplicationStateChanged(state);
      std::atomic<bool> rested = false;
      auto look = owl::async::thread<std::jthread>::create(
          "look", [&rested](const std::stop_token& stop) {
            while (!stop.stop_requested() && !rested) {
              std::this_thread::sleep_for(std::chrono::milliseconds(5));
              rested = !atWork();
            }
          });
      turn();
      look.finish();
      QVERIFY(rested);
    }
  }
};

int main(int argc, char* argv[]) {
  const WatchedApp<QGuiApplication> app(argc, argv);
  TestOwlFront test;
  QTEST_SET_MAIN_SOURCE_PATH
  return QTest::qExec(&test, argc, argv);
}

#include "tst_owlfront.moc"

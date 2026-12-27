// SPDX-License-Identifier: BSD-3-Clause

#include <owl/async/thread.h>

#include <QString>
#include <QTest>
#include <QTimer>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <string_view>
#include <thread>

#include "applog.h"
#include "threadwatch.h"

// The app's threads watched (src/core/threadwatch.h).
using owl::core::ThreadWatch;
using owl::core::applog::AppLog;
using namespace std::chrono_literals;

namespace {

bool logged(const QString& text) {
  AppLog::instance().flush();
  return std::ranges::any_of(
      AppLog::instance().ring().since(0),
      [&text](const auto& line) { return line.record.message.contains(text); });
}

}  // namespace

class TestThreadWatch : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    QVERIFY(AppLog::instance().setLevelName(QStringLiteral("debug")));
  }

  void aStalledGuiIsInTheLog() {
    const ThreadWatch watch;
    QTest::qWait(300);  // At rest: nothing to say.
    QVERIFY(!logged(QStringLiteral("gui (loop")));
    QTimer::singleShot(0, this, [] { std::this_thread::sleep_for(1500ms); });
    QTest::qWait(1700);
    QVERIFY(logged(QStringLiteral("gui (loop")));
    QTRY_VERIFY(logged(QStringLiteral("gui goes on")));
  }

  // With whom to ask, the log also says where the thread is stuck.
  void aStallSaysWhere() {
    const ThreadWatch watch([](std::string_view name) {
      return name == "gui" ? QStringLiteral("a slow call") : QString();
    });
    QTimer::singleShot(0, this, [] { std::this_thread::sleep_for(1500ms); });
    QTest::qWait(1700);
    QVERIFY(logged(QStringLiteral("gui is in\na slow call")));
    // And, in a build with the profiler, its call stack, function by function.
    QTRY_VERIFY(logged(QStringLiteral("the call stack of gui (")));
    QVERIFY(logged(QStringLiteral("TestThreadWatch::aStallSaysWhere")));
  }

  void theListNamesThemAll() {
    const ThreadWatch watch;
    std::atomic<bool> up = false;
    std::atomic<bool> let = false;
    auto thread =
        owl::async::thread<std::jthread>::create("listed", [&up, &let] {
          const owl::async::Busy busy("count sheep");
          up = true;
          while (!let) std::this_thread::sleep_for(1ms);
        });
    QTRY_VERIFY(up);
    QVERIFY(ThreadWatch::list().contains(QStringLiteral("gui  loop")));
    QVERIFY(ThreadWatch::list().contains(QStringLiteral("listed  jthread")));
    QVERIFY(ThreadWatch::list().contains(QStringLiteral("\"count sheep\"")));
    QVERIFY(!ThreadWatch::list().contains(QStringLiteral("asked to end")));
    thread.ask_to_die();
    QVERIFY(ThreadWatch::list().contains(QStringLiteral("asked to end")));
    let = true;
  }

  // One still at work when the app ends is named.
  void whoOutlivesTheAppIsNamed() {
    std::atomic<bool> up = false;
    std::atomic<bool> let = false;
    auto watch = std::make_unique<ThreadWatch>();
    const auto left =
        owl::async::thread<std::jthread>::create("left", [&up, &let] {
          const owl::async::Busy busy("late work");
          up = true;
          while (!let) std::this_thread::sleep_for(1ms);
        });
    QTRY_VERIFY(up);
    watch.reset();
    let = true;
    QVERIFY(logged(QStringLiteral("left (jthread) outlived the app")));
  }
};

QTEST_GUILESS_MAIN(TestThreadWatch)
#include "tst_threadwatch.moc"

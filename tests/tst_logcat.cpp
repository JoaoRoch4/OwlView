// SPDX-License-Identifier: BSD-3-Clause

#include <owl/async/registry.h>
#include <owl/log/level.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QString>
#include <QStringList>
#include <QTest>
#include <algorithm>

#include "applog.h"
#include "logcat.h"

// Android's log into the app's (src/android/app/logcat.h), with a shell
// script in logcat's place.
using owl::android::app::Logcat;
using owl::core::applog::AppLog;

namespace {

/** How many of the log's lines hold text. */
int logged(const QString& text) {
  AppLog::instance().flush();
  const auto lines = AppLog::instance().ring().since(0);
  return static_cast<int>(
      std::ranges::count_if(lines, [&text](const auto& line) {
        return line.record.category == QStringLiteral("owl.android.logcat") &&
               line.record.message.contains(text);
      }));
}

QStringList script(const QString& text) { return {QStringLiteral("-c"), text}; }

}  // namespace

class TestLogcat : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    QCoreApplication::setApplicationName(QStringLiteral("Media Test"));
    QVERIFY(AppLog::instance().setLevelName(QStringLiteral("debug")));
  }

  void aLineIsReadInParts() {
    const auto line =
        Logcat::parse("W/CCodec  ( 1234): setup: size (10): bad\n");
    QVERIFY(line.has_value());
    QCOMPARE(line->level, owl::log::Level::kWarning);
    QCOMPARE(line->tag, QStringLiteral("CCodec"));
    QCOMPARE(line->message, QStringLiteral("setup: size (10): bad"));
    QCOMPARE(Logcat::parse("F/libc(1): Fatal")->level, owl::log::Level::kError);
    QCOMPARE(Logcat::parse("V/A(b)(1): x")->tag, QStringLiteral("A(b)"));
    QVERIFY(!Logcat::parse("--------- beginning of main"));
    QVERIFY(!Logcat::parse(""));
    QVERIFY(!Logcat::parse("X/Tag(1): no such level"));
    QVERIFY(!Logcat::parse("I/no parts"));
  }

  // What the app wrote there itself never comes back: it would for ever.
  void theAppsOwnLinesAreLeftOut() {
    QVERIFY(Logcat::isQts(QStringLiteral("owl.android.logcat")));
    QVERIFY(Logcat::isQts(QStringLiteral("qt.multimedia")));
    QVERIFY(Logcat::isQts(QStringLiteral("Media_Test")));
    QVERIFY(Logcat::isQts(QStringLiteral("Media Test")));
    QVERIFY(!Logcat::isQts(QStringLiteral("CCodec")));
  }

  void theLinesJoinTheLogAndTheEndIsQuick() {
    Logcat logcat(
        QStringLiteral("/bin/sh"),
        script(QStringLiteral("echo 'E/Codec( 1): came one';"
                              "echo 'I/owl.app( 1): came own';"
                              "echo 'D/Gl( 1): came two'; exec sleep 100")));
    logcat.setLevel(QStringLiteral("debug"));
    QVERIFY(logcat.running());
    QTRY_COMPARE(logged(QStringLiteral("came")), 2);
    QCOMPARE(logged(QStringLiteral("Codec: came one")), 1);
    QElapsedTimer timer;
    timer.start();
    logcat.setLevel(QStringLiteral("off"));
    QVERIFY(!logcat.running());
    QVERIFY(timer.elapsed() < 3000);
    QVERIFY(std::ranges::none_of(owl::async::threads(), [](const auto& thread) {
      return thread.name == "logcat";
    }));
  }

  // Stopped the moment it began, or with a program that isn't there: no
  // thread is left waiting.
  void aHurriedEndAndAMissingProgram() {
    for (int i = 0; i < 20; ++i) {
      Logcat logcat(QStringLiteral("/bin/sh"),
                    script(QStringLiteral("exec sleep 100")));
      logcat.setLevel(QStringLiteral("info"));
    }
    Logcat missing(QStringLiteral("/no/such/logcat"),
                   QStringList{QStringLiteral("x")});
    missing.setLevel(QStringLiteral("info"));
    QTest::qWait(50);
  }

  void offAndroidThereIsNone() {
    Logcat logcat;
    logcat.setLevel(QStringLiteral("debug"));
    QVERIFY(!logcat.running());
    QVERIFY(Logcat::dump().isEmpty());
  }
};

QTEST_GUILESS_MAIN(TestLogcat)
#include "tst_logcat.moc"

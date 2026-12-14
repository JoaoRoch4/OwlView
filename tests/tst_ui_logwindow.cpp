// SPDX-License-Identifier: BSD-3-Clause
// The log window (LogWindow.qml, docs/superpowers/specs/2026-12-14-janela-
// de-log-design.md §5) as the finger uses it, from Settings → Log
// (LogSettings.qml): opened with a tap, the Warning chip hiding the Info
// lines, `level warning` typed and run keeping a later info line out of the
// log, the up arrow bringing the last command back, and Copy putting the
// shown lines on the clipboard.

#include <QClipboard>
#include <QGuiApplication>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QTest>
#include <QVariant>

#include "appcommands.h"
#include "applog.h"
#include "applogcalls.h"
#include "categories.h"
#include "preferences.h"
#include "uiharness.h"

namespace {

namespace applog = owl::core::applog;

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  owl::core::commands::AppCommands commands;
  UiHarness ui;  // Last: its items go first.
  QQuickItem* settings = nullptr;  // LogSettings, once open() made it.

  bool open() {
    settings = ui.load(QStringLiteral("MediaPlayer"),
                   QStringLiteral("LogSettings"),
                   {{QStringLiteral("commands"),
                     QVariant::fromValue(&commands)}});
    return settings != nullptr;
  }

  QQuickItem* find(const char* name) const {
    return ui.find(QString::fromLatin1(name));
  }

  /** The window opened by Settings → Log's button, as a tap does it. */
  bool openWindow() {
    QQuickItem* button = find("openLog");
    if (button == nullptr) return false;
    ui.tap(button);
    return QTest::qWaitFor(
        [this] {
          const QQuickItem* list = find("logList");
          return list != nullptr && list->isVisible();
        },
        5000);
  }

  /** How many lines the window shows. */
  int shown() const {
    const QQuickItem* list = find("logList");
    return list != nullptr ? list->property("count").toInt() : -1;
  }
};

/** Whether the ring's lines hold text. */
bool logged(const QString& text) {
  applog::AppLog::instance().flush();
  for (const auto& line : applog::AppLog::instance().ring().since(0)) {
    if (line.record.message.contains(text)) return true;
  }
  return false;
}

}  // namespace

class TestUiLogWindow : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
    applog::AppLog::instance().setEnabled(true);
    applog::AppLog::instance().setLevelName(QStringLiteral("debug"));
  }

  void itOpensFromTheLogTab() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.find("logLevelChoice"));
    QVERIFY(scene.openWindow());
    scene.ui.shot(QStringLiteral("open"));
  }

  // Settings → Log → Log level → Off: the preference is off (main.cpp hands
  // it to AppLog::setLevelName, which tst_applog proves switches the log
  // off; the user, 2026-12-14: "Nao tem opção pra desligar o log que
  // consome processador").
  void theLevelChoiceSwitchesTheLogOff() {
    Scene scene;
    QVERIFY(scene.open());
    scene.settings->setProperty("open", true);
    QQuickItem* off = nullptr;
    QTRY_VERIFY((off = scene.find("logLevelChoice-0")) != nullptr);
    QTRY_VERIFY(off->isVisible() && off->height() > 0);
    scene.ui.tap(off);
    QTRY_COMPARE(scene.prefs.logLevel(), QStringLiteral("off"));
  }

  void theWarningChipHidesTheInfoLines() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.openWindow());
    applog::info(applog::kApp, "chip test: an info line");
    applog::warning(applog::kApp, "chip test: a warning line");
    applog::AppLog::instance().flush();
    QTRY_VERIFY(scene.shown() >= 2);
    QQuickItem* chip = scene.find("logLevel-Warning");
    QVERIFY(chip);
    scene.ui.tap(chip);
    QQuickItem* filter = scene.find("logFilter");
    QVERIFY(filter);
    filter->setProperty("text", QStringLiteral("chip test"));
    QTRY_COMPARE(scene.shown(), 1);
    scene.ui.shot(QStringLiteral("warnings"));
  }

  // The box runs `level warning`: an info line after it reaches neither
  // the window nor the log (the ring and the file are the same sink).
  void theLevelCommandKeepsALaterInfoOut() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.openWindow());
    QQuickItem* box = scene.find("logCommand");
    QVERIFY(box);
    scene.ui.tap(box);
    QTRY_VERIFY(box->hasActiveFocus());
    scene.ui.type(QStringLiteral("level warning"));
    QTest::keyClick(&scene.ui.view(), Qt::Key_Return);
    QTRY_COMPARE(scene.prefs.logLevel(), QStringLiteral("warning"));
    QCOMPARE(box->property("text").toString(), QString());
    applog::info(applog::kApp, "after the level: hidden");
    applog::warning(applog::kApp, "after the level: kept");
    QVERIFY(logged(QStringLiteral("after the level: kept")));
    QVERIFY(!logged(QStringLiteral("after the level: hidden")));
    QQuickItem* filter = scene.find("logFilter");
    filter->setProperty("text", QStringLiteral("after the level"));
    QTRY_COMPARE(scene.shown(), 1);
  }

  void theUpArrowBringsTheLastCommandBack() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.openWindow());
    QQuickItem* box = scene.find("logCommand");
    QVERIFY(box);
    scene.ui.tap(box);
    QTRY_VERIFY(box->hasActiveFocus());
    scene.ui.type(QStringLiteral("help"));
    QTest::keyClick(&scene.ui.view(), Qt::Key_Return);
    QTRY_COMPARE(box->property("text").toString(), QString());
    QTest::keyClick(&scene.ui.view(), Qt::Key_Up);
    QTRY_COMPARE(box->property("text").toString(), QStringLiteral("help"));
  }

  void copyPutsTheShownLinesOnTheClipboard() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.openWindow());
    applog::warning(applog::kApp, "copy test: this one");
    applog::info(applog::kApp, "copy test: not this one");
    applog::AppLog::instance().flush();
    QQuickItem* filter = scene.find("logFilter");
    QVERIFY(filter);
    filter->setProperty("text", QStringLiteral("copy test"));
    QTRY_COMPARE(scene.shown(), 2);
    scene.ui.tap(scene.find("logLevel-Warning"));
    QTRY_COMPARE(scene.shown(), 1);
    QGuiApplication::clipboard()->clear();
    QQuickItem* copy = scene.find("logCopy");
    QVERIFY(copy);
    scene.ui.tap(copy);
    QTRY_VERIFY(QGuiApplication::clipboard()->text().contains(
        QStringLiteral("copy test: this one")));
    QVERIFY(!QGuiApplication::clipboard()->text().contains(
        QStringLiteral("not this one")));
  }
};

QTEST_MAIN(TestUiLogWindow)
#include "tst_ui_logwindow.moc"

// SPDX-License-Identifier: BSD-3-Clause
// The log window (LogWindow.qml, docs/superpowers/specs/2026-12-14-janela-
// de-log-design.md §5) as the finger uses it, from Settings → Log
// (LogSettings.qml): opened with a tap, the level boxes (shown and kept,
// none checked switching the log off), the Info box hiding the Info lines,
// `level warning` typed and run keeping a later info line out of the log,
// the up arrow bringing the last command back, and Copy putting the shown
// lines on the clipboard.

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQuickItem>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QVariant>
#include <array>

#include "appcommands.h"
#include "applog.h"
#include "applogcalls.h"
#include "categories.h"
#include "filebrowser.h"
#include "preferences.h"
#include "uiharness.h"

namespace {

namespace applog = owl::core::applog;

struct Scene {
  owl::core::Preferences prefs{nullptr};  // The app's singleton.
  owl::core::commands::AppCommands commands;
  UiHarness ui;  // Last: its items go first.

  // The log is off by default (2026-12-16): these scenes look at its lines,
  // so it starts on, at every level, as a user switches it on.
  Scene() { prefs.setLogLevel(QStringLiteral("debug")); }

  bool open() {
    return ui.load(QStringLiteral("Ui"), QStringLiteral("LogSettings"),
                   {{QStringLiteral("commands"),
                     QVariant::fromValue(&commands)}}) != nullptr;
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
    // The level is chosen in the window only (the user, 2026-12-14: "tira
    // aquela escolha nos configs deixa só no modal").
    QVERIFY(!scene.find("logLevelChoice"));
    QVERIFY(scene.openWindow());
    scene.ui.shot(QStringLiteral("open"));
  }

  // The window's boxes are the log's level: they open from the saved one,
  // and unchecking them all switches the log off (main.cpp hands
  // Preferences.logLevel to AppLog::setLevelName, which tst_applog proves
  // takes "off"; the user, 2026-12-14: "Nao tem opção pra desligar o log
  // que consome processador", "Em vez de ser abas coloca uma só aba e
  // chekbox pra verbosidade").
  void uncheckingEveryLevelSwitchesTheLogOff() {
    Scene scene;
    scene.prefs.setLogLevel(QStringLiteral("warning"));
    QVERIFY(scene.open());
    QVERIFY(scene.openWindow());
    const std::array<const char*, 4> names{"logShow-Debug", "logShow-Info",
                                           "logShow-Warning", "logShow-Error"};
    QVERIFY(!scene.find(names[0])->property("checked").toBool());
    QVERIFY(!scene.find(names[1])->property("checked").toBool());
    QVERIFY(scene.find(names[2])->property("checked").toBool());
    QVERIFY(scene.find(names[3])->property("checked").toBool());
    scene.ui.tap(scene.find(names[1]));
    QTRY_COMPARE(scene.prefs.logLevel(), QStringLiteral("info"));
    scene.ui.tap(scene.find(names[1]));
    QTRY_COMPARE(scene.prefs.logLevel(), QStringLiteral("warning"));
    scene.ui.tap(scene.find(names[2]));
    QTRY_COMPARE(scene.prefs.logLevel(), QStringLiteral("error"));
    scene.ui.tap(scene.find(names[3]));
    QTRY_COMPARE(scene.prefs.logLevel(), QStringLiteral("off"));
    scene.ui.shot(QStringLiteral("off"));
  }

  void uncheckingInfoHidesTheInfoLines() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.openWindow());
    applog::info(applog::kApp, "box test: an info line");
    applog::warning(applog::kApp, "box test: a warning line");
    applog::AppLog::instance().flush();
    QTRY_VERIFY(scene.shown() >= 2);
    // One tab, a box per level (the user, 2026-12-14: "Em vez de ser abas
    // coloca uma só aba e chekbox pra verbosidade"): Info unchecked.
    QQuickItem* info = scene.find("logShow-Info");
    QVERIFY(info);
    QVERIFY(info->property("checked").toBool());
    scene.ui.tap(info);
    QTRY_VERIFY(!info->property("checked").toBool());
    QQuickItem* filter = scene.find("logFilter");
    QVERIFY(filter);
    filter->setProperty("text", QStringLiteral("box test"));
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

  // Export (the user, 2026-12-22: "Faz um botão que exporta o log do AllView
  // para um arquivo"): a file in the storage's Download folder, and a line
  // that says where.
  void exportWritesAFileInDownload() {
    const QDir folder(
        QDir(owl::storage::FileBrowser::storagePath()).filePath("Download"));
    const QStringList pattern{QStringLiteral("OwlView-log-*.txt")};
    const QStringList before = folder.entryList(pattern);
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.openWindow());
    QQuickItem* button = scene.find("logExport");
    QVERIFY(button);
    scene.ui.tap(button);
    QQuickItem* toast = scene.find("logToast");
    QVERIFY(toast);
    QTRY_VERIFY(toast->isVisible());
    scene.ui.shot(QStringLiteral("exported"));
    QStringList made = folder.entryList(pattern);
    for (const QString& old : before) made.removeAll(old);
    QCOMPARE(made.size(), 1);
    QVERIFY(QFile::remove(folder.filePath(made.constFirst())));
  }

  // Settings → Log: Android's log joins or not, kept.
  void theLogcatSwitchIsKept() {
    Scene scene;
    QVERIFY(scene.open());
    QVERIFY(scene.prefs.captureLogcat());
    scene.ui.tap(scene.find("logcatToggle"));
    QTRY_VERIFY(!scene.prefs.captureLogcat());
    QVERIFY(!QSettings().value(QStringLiteral("captureLogcat")).toBool());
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
    scene.ui.tap(scene.find("logShow-Info"));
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

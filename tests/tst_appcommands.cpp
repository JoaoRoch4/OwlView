// SPDX-License-Identifier: BSD-3-Clause

// The app's commands (src/core/commands): one table the log window's command
// box and the agent server both call. A typed line is split into a name and
// its arguments; the log commands act on the real log; an unknown name says
// so and offers the names that look like it.

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QTimer>

#include "appcommands.h"
#include "applog.h"
#include "preferences.h"

namespace {

namespace commands = owl::core::commands;

QJsonObject parsedJson(const QString& text) {
  return QJsonDocument::fromJson(text.toUtf8()).object();
}

}  // namespace

class TestAppCommands : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // `showTab tab=files`: the first word is the name, a `key=value` word an
  // argument.
  void aLineSplitsIntoNameAndArguments() {
    const auto parsed =
        commands::parseLine(QStringLiteral("showTab tab=files"));
    QVERIFY(parsed.has_value());
    QCOMPARE(parsed->name, QStringLiteral("showTab"));
    QCOMPARE(parsed->args,
             QJsonObject({{QStringLiteral("tab"), QStringLiteral("files")}}));
  }

  // A quoted value keeps its spaces.
  void aQuotedValueKeepsItsSpaces() {
    const auto parsed = commands::parseLine(QStringLiteral("play url=\"a b\""));
    QVERIFY(parsed.has_value());
    QCOMPARE(parsed->args.value(QStringLiteral("url")).toString(),
             QStringLiteral("a b"));
  }

  // Only the first `=` splits: the value may have more.
  void onlyTheFirstEqualsSplits() {
    const auto parsed = commands::parseLine(QStringLiteral("x a=b=c"));
    QVERIFY(parsed.has_value());
    QCOMPARE(parsed->args,
             QJsonObject({{QStringLiteral("a"), QStringLiteral("b=c")}}));
  }

  // Words without `=` join as the value: `filter some text`.
  void plainWordsAreTheValue() {
    const auto parsed = commands::parseLine(QStringLiteral("filter some text"));
    QVERIFY(parsed.has_value());
    QCOMPARE(parsed->args.value(QStringLiteral("value")).toString(),
             QStringLiteral("some text"));
  }

  // An empty line and an open quote are not commands.
  void anEmptyLineOrAnOpenQuoteIsNone() {
    QVERIFY(!commands::parseLine(QStringLiteral("   ")).has_value());
    QVERIFY(!commands::parseLine(QStringLiteral("play url=\"a b")).has_value());
  }

  // What the app runs on, a line each, as the log starts with it.
  void infoSaysTheHardware() {
    commands::AppCommands app;
    const QString reply = app.run(QStringLiteral("info"));
    QVERIFY2(reply.contains(QStringLiteral("cpu: ")), qPrintable(reply));
    QVERIFY2(reply.contains(QStringLiteral("\nqt: ")), qPrintable(reply));
  }

  // `help` keeps the descriptions' "…": they are UTF-8, and read as Latin-1
  // its three bytes came out as three letters, "â€¦" (the bridge, 0.1.171).
  void helpKeepsTheEllipsis() {
    commands::AppCommands app;
    const QString reply = app.run(QStringLiteral("help"));
    QVERIFY2(reply.contains(QStringLiteral("home — the home screen [tab=…]")),
             qPrintable(reply));
    QVERIFY2(!reply.contains(QChar(0x00E2)), qPrintable(reply));
  }

  // `quit` ends the app as the server's Close does: the event loop returns.
  void quitEndsTheApp() {
    commands::AppCommands app;
    QSignalSpy quitting(qApp, &QCoreApplication::aboutToQuit);
    QTimer::singleShot(0, qApp, [&app] { app.run(QStringLiteral("quit")); });
    QCOMPARE(QCoreApplication::exec(), 0);
    QCOMPARE(quitting.count(), 1);
  }

  // An unknown name answers so, with the names that look like it.
  void anUnknownNameOffersTheLikeOnes() {
    commands::AppCommands app;
    const QString reply = app.run(QStringLiteral("shwTab tab=files"));
    QVERIFY2(reply.contains(QStringLiteral("unknown command")),
             qPrintable(reply));
    QVERIFY2(reply.contains(QStringLiteral("showTab")), qPrintable(reply));
    const QJsonObject json =
        parsedJson(app.run(QStringLiteral("nope"), QJsonObject()));
    QVERIFY(json.value(QStringLiteral("error"))
                .toString()
                .contains(QStringLiteral("unknown command")));
  }

  // `level warning` sets the preference, which the log follows.
  void levelSetsThePreference() {
    owl::core::Preferences prefs(nullptr);
    commands::AppCommands app;
    const QString reply = app.run(QStringLiteral("level warning"));
    QVERIFY2(!reply.startsWith(QStringLiteral("error")), qPrintable(reply));
    QCOMPARE(prefs.logLevel(), QStringLiteral("warning"));
    QVERIFY(app.run(QStringLiteral("level loud"))
                .startsWith(QStringLiteral("error")));
    QCOMPARE(prefs.logLevel(), QStringLiteral("warning"));
    QVERIFY(
        app.run(QStringLiteral("level")).contains(QStringLiteral("warning")));
  }

  // `log off` switches the Logger off and ends the log's thread, `log on`
  // switches it on; the next line starts the thread again.
  void logOffAndOn() {
    auto& log = owl::core::applog::AppLog::instance();
    // At info, the reply to `log on` is a line, which starts the thread.
    QVERIFY(log.setLevelName(QStringLiteral("info")));
    commands::AppCommands app;
    app.run(QStringLiteral("log off"));
    QVERIFY(!log.logger().enabled());
    QVERIFY(!log.threadRunning());
    app.run(QStringLiteral("log on"));
    QVERIFY(log.logger().enabled());
    QVERIFY(log.threadRunning());
    QVERIFY(app.run(QStringLiteral("log maybe"))
                .startsWith(QStringLiteral("error")));
  }

  // `blur on` blurs every thumbnail and `blur off` shows them (the user,
  // 2026-12-26: "Adiciona um comando blur on/off para borrar as thumbs"), from
  // a line or from the server's JSON; alone, it says which.
  void blurOnAndOff() {
    owl::core::Preferences prefs(nullptr);
    prefs.setBlurThumbs(false);
    commands::AppCommands app;
    QCOMPARE(app.run(QStringLiteral("blur on")), QStringLiteral("blur on"));
    QVERIFY(prefs.blurThumbs());
    QCOMPARE(app.run(QStringLiteral("blur")), QStringLiteral("blur on"));
    QVERIFY(prefs.blurThumbs());
    QVERIFY(app.run(QStringLiteral("blur maybe"))
                .startsWith(QStringLiteral("error")));
    QVERIFY(prefs.blurThumbs());
    const QJsonObject done = parsedJson(app.run(
        QStringLiteral("blur"),
        QJsonObject({{QStringLiteral("state"), QStringLiteral("off")}})));
    QCOMPARE(done.value(QStringLiteral("text")).toString(),
             QStringLiteral("blur off"));
    QVERIFY(!prefs.blurThumbs());
  }

  // `blur off` while the phone's lock asks: it says so, and hides nothing less.
  void blurOffWaitsForTheLock() {
    owl::core::Preferences prefs(nullptr, [] {});
    prefs.setBlurThumbs(true);
    commands::AppCommands app;
    const QString reply = app.run(QStringLiteral("blur off"));
    QVERIFY2(reply.startsWith(QStringLiteral("blur on until")),
             qPrintable(reply));
    QVERIFY(prefs.blurThumbs());
  }

  // `clear` and `filter x` are for the window: signals.
  void clearAndFilterAreSignals() {
    commands::AppCommands app;
    QSignalSpy cleared(&app, &commands::AppCommands::clearRequested);
    QSignalSpy filtered(&app, &commands::AppCommands::filterRequested);
    app.run(QStringLiteral("clear"));
    app.run(QStringLiteral("filter thumbs: x"));
    QCOMPARE(cleared.count(), 1);
    QCOMPARE(filtered.count(), 1);
    QCOMPARE(filtered.at(0).at(0).toString(), QStringLiteral("thumbs: x"));
  }

  // Every thumbnail made now, or that ended (the user, 2026-12-24).
  void theThumbnailCacheIsAsked() {
    commands::AppCommands app;
    QSignalSpy asked(&app, &commands::AppCommands::thumbCacheRequested);
    app.run(QStringLiteral("thumbCache"));
    app.run(QStringLiteral("thumbCache stop=1"));
    QCOMPARE(asked.count(), 2);
    QCOMPARE(asked.at(0).at(0).toBool(), false);
    QCOMPARE(asked.at(1).at(0).toBool(), true);
  }

  // home and drawer go to the screen as signals, from a line or from the
  // server's JSON alike.
  void homeAndDrawerAreSignals() {
    commands::AppCommands app;
    QSignalSpy home(&app, &commands::AppCommands::homeRequested);
    QSignalSpy drawer(&app, &commands::AppCommands::drawerRequested);
    app.run(QStringLiteral("home tab=folders"));
    const QJsonObject done = parsedJson(app.run(
        QStringLiteral("drawer"),
        QJsonObject({{QStringLiteral("which"), QStringLiteral("playlist")}})));
    QVERIFY(done.value(QStringLiteral("done")).toBool());
    QCOMPARE(home.at(0).at(0).toString(), QStringLiteral("folders"));
    QCOMPARE(drawer.at(0).at(0).toString(), QStringLiteral("playlist"));
  }

  // `help` lists every command; names() and complete() too.
  void helpListsThemAll() {
    commands::AppCommands app;
    const QString help = app.run(QStringLiteral("help"));
    const QStringList names = app.names();
    QCOMPARE(names.size(), 17);
    for (const QString& name : names) {
      QVERIFY2(help.contains(name), qPrintable(name));
    }
    QCOMPARE(app.complete(QStringLiteral("sh")),
             QStringList{QStringLiteral("showTab")});
    QVERIFY(app.complete(QStringLiteral("")).size() == names.size());
  }

  // A command and its reply reach the log.
  void aCommandIsLogged() {
    auto& log = owl::core::applog::AppLog::instance();
    log.logger().set_enabled(true);
    QVERIFY(log.setLevelName(QStringLiteral("info")));
    commands::AppCommands app;
    const qint64 before = log.ring().last();
    app.run(QStringLiteral("filter abc"));
    log.flush();
    bool seen = false;
    for (const auto& line : log.ring().since(before)) {
      if (line.record.message == QStringLiteral("> filter abc")) seen = true;
    }
    QVERIFY(seen);
  }
};

QTEST_MAIN(TestAppCommands)
#include "tst_appcommands.moc"

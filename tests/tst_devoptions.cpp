// SPDX-License-Identifier: BSD-3-Clause

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "bridgeserver.h"
#include "devoptions.h"

// The command line main() reads before anything starts (DevOptions): the
// URL to play, --browse, and the developer options, which only change the
// app once applied.
class TestDevOptions : public QObject {
  Q_OBJECT

 private slots:
  void nothingAskedIsTheDefaults() {
    const owl::core::DevOptions options =
        owl::core::DevOptions::parse({QStringLiteral("app")});
    QVERIFY(options.source.isEmpty());
    QVERIFY(!options.browse);
    QVERIFY(!options.scratch);
    QVERIFY(!options.sw_decode);
    QVERIFY(options.rhi.isEmpty());
  }

  // The first positional argument: a link, or a file of the current folder
  // (QUrl::fromUserInput reads a name that isn't one as a host).
  void theUrlToPlay() {
    const owl::core::DevOptions link = owl::core::DevOptions::parse(
        {QStringLiteral("app"), QStringLiteral("https://x.test/v")});
    QCOMPARE(link.source, QUrl(QStringLiteral("https://x.test/v")));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile clip(dir.filePath(QStringLiteral("clip.mp4")));
    QVERIFY(clip.open(QIODevice::WriteOnly));
    clip.close();
    const QString before = QDir::currentPath();
    QVERIFY(QDir::setCurrent(dir.path()));
    const owl::core::DevOptions file = owl::core::DevOptions::parse(
        {QStringLiteral("app"), QStringLiteral("clip.mp4")});
    QDir::setCurrent(before);
    QCOMPARE(file.source, QUrl::fromLocalFile(clip.fileName()));
  }

  void theOptions() {
    const owl::core::DevOptions options = owl::core::DevOptions::parse(
        {QStringLiteral("app"), QStringLiteral("--browse"),
         QStringLiteral("--scratch"), QStringLiteral("--sw-decode"),
         QStringLiteral("--rhi=vulkan"), QStringLiteral("--a11y")});
    QVERIFY(options.browse);
    QVERIFY(options.scratch);
    QVERIFY(options.sw_decode);
    QCOMPARE(options.rhi, QStringLiteral("vulkan"));
  }

  // --debug-bridge, in every app (the user, 2026-12-14: "Coloca o server
  // de debug em todas as versões").
  void theDebugBridgeInEveryApp() {
    QVERIFY(owl::core::DevOptions::parse(
                {QStringLiteral("app"), QStringLiteral("--debug-bridge")})
                .debug_bridge);
    QVERIFY(
        !owl::core::DevOptions::parse({QStringLiteral("app")}).debug_bridge);
  }

  // With no token written (the release app has no run-as), the app draws
  // one: long enough for the bridge, without the letters mistaken for each
  // other, new each time.
  void aDrawnToken() {
    const QString first = owl::core::DevOptions::drawToken();
    const QString second = owl::core::DevOptions::drawToken();
    QCOMPARE(first.size(), 24);
    QVERIFY(first.size() >=
            owl::connection::bridge::BridgeServer::kMinDebugToken);
    QVERIFY(first != second);
    for (const QChar ch : first) {
      QVERIFY2(ch.isLetterOrNumber() && !QStringLiteral("0O1lI").contains(ch),
               qPrintable(first));
    }
  }

  // Applied: --scratch keeps a separate saved session (another app name,
  // so other settings files); the others go to Qt's environment.
  void applyingThem() {
    const QString name = QCoreApplication::applicationName();
    owl::core::DevOptions::parse({QStringLiteral("app")}).apply();
    QCOMPARE(QCoreApplication::applicationName(), name);
    owl::core::DevOptions::parse({QStringLiteral("app"),
                                  QStringLiteral("--scratch"),
                                  QStringLiteral("--rhi=opengl")})
        .apply();
    QCOMPARE(QCoreApplication::applicationName(),
             QStringLiteral("MediaPlayer Scratch"));
    QCOMPARE(qgetenv("QSG_RHI_BACKEND"), QByteArray("opengl"));
    QCoreApplication::setApplicationName(name);
  }
};

QTEST_GUILESS_MAIN(TestDevOptions)
#include "tst_devoptions.moc"

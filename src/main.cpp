// Copyright (C) 2021 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QtPlugin>
#include <memory>

#include "apptranslator.h"
#include "filebrowser.h"
#include "framehint.h"
#include "mediadb.h"
#include "mediaindex.h"
#include "openwith.h"
#include "preferences.h"
#include "thumbservice.h"

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif
#ifdef MEDIAPLAYER_DEBUG_BRIDGE
#include <QFile>
#include <QStandardPaths>

#include "bridgeserver.h"
#include "debuglog.h"
#endif

// AVIF pictures (src/avifhandler.h), a static image format plugin.
Q_IMPORT_PLUGIN(AvifPlugin)
// JPEG XL (src/jxlhandler.h) and cameras' RAW photos (src/rawhandler.h).
Q_IMPORT_PLUGIN(JxlPlugin)
Q_IMPORT_PLUGIN(RawPlugin)
#ifdef Q_OS_ANDROID
// HEIC/HEIF through Android's decoder (src/heifhandler.h).
Q_IMPORT_PLUGIN(HeifPlugin)
#endif

// An exception ends the app, as in any Qt app.
// NOLINTNEXTLINE(bugprone-exception-escape)
int main(int argc, char* argv[]) {
#ifdef MEDIAPLAYER_DEBUG_BRIDGE
  // The debug app's log in memory, from its first line (/debug/log).
  debuglog::install();
#endif
  QGuiApplication app(argc, argv);

  QCoreApplication::setApplicationName("MediaPlayer Example");
  QCoreApplication::setOrganizationName("QtProject");
  QCoreApplication::setApplicationVersion(QT_VERSION_STR);
  QCommandLineParser parser;
  parser.setApplicationDescription(
      QCoreApplication::translate("main", "Qt Quick MediaPlayer Example"));
  parser.addHelpOption();
  parser.addVersionOption();
  parser.addPositionalArgument(
      "url", QCoreApplication::translate("main", "The URL(s) to open."));
  // Developer options, for tests. A release build ignores am start's
  // applicationArguments extra, so they come in an extra of their own:
  //   am start -n ... --es devArgs "--scratch --rhi=vulkan <url>"
  const QCommandLineOption rhi_option(
      "rhi",
      QCoreApplication::translate("main",
                                  "Qt Quick's graphics API (QSG_RHI_BACKEND), "
                                  "such as vulkan or opengl."),
      "api");
  const QCommandLineOption sw_decode_option(
      "sw-decode", QCoreApplication::translate(
                       "main", "Decode in software, without MediaCodec."));
  const QCommandLineOption scratch_option(
      "scratch",
      QCoreApplication::translate("main",
                                  "Keep a separate saved session (playlist and "
                                  "positions), leaving the usual one alone."));
  const QCommandLineOption browse_option(
      "browse",
      QCoreApplication::translate("main", "Open the file browser at start."));
  // Read by PlayerActivity (Java), before Qt starts: named here so the parser
  // takes it.
  const QCommandLineOption a11y_option(
      "a11y", QCoreApplication::translate(
                  "main",
                  "Keep Qt's accessibility bridge on (Android), for "
                  "uiautomator."));
  parser.addOptions({rhi_option, sw_decode_option, scratch_option,
                     browse_option, a11y_option});
#ifdef MEDIAPLAYER_DEBUG_BRIDGE
  // The debug bridge (docs/superpowers/specs/2026-11-18-ponte-de-debug-
  // design.md): its token is the file adb wrote into the app's own folder
  // (run-as), which no other app can write: the activity is exported, so a
  // token in the intent would let any app in.
  const QCommandLineOption debug_bridge_option(
      "debug-bridge",
      QCoreApplication::translate(
          "main",
          "Answer /debug/* on 127.0.0.1:8746, with the token in the "
          "app's debug-bridge.token."));
  parser.addOption(debug_bridge_option);
#endif
  QStringList arguments = QCoreApplication::arguments();
#ifdef Q_OS_ANDROID
  const QJniObject intent =
      QJniObject(QNativeInterface::QAndroidApplication::context().object())
          .callObjectMethod("getIntent", "()Landroid/content/Intent;");
  if (intent.isValid()) {
    const QJniObject extra = intent.callObjectMethod(
        "getStringExtra", "(Ljava/lang/String;)Ljava/lang/String;",
        QJniObject::fromString(QStringLiteral("devArgs")).object<jstring>());
    if (extra.isValid()) {
      arguments += extra.toString().split(u' ', Qt::SkipEmptyParts);
    }
  }
#endif
  parser.process(arguments);

  if (parser.isSet(rhi_option)) {
    qputenv("QSG_RHI_BACKEND", parser.value(rhi_option).toUtf8());
  }
  if (parser.isSet(sw_decode_option)) {
    // Set but empty: Qt's FFmpeg backend then uses no hardware device.
    qputenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES", "");
  }
  if (parser.isSet(scratch_option)) {
    // QSettings (PlaylistModel, PlayerSession) files are per application name.
    QCoreApplication::setApplicationName("MediaPlayer Scratch");
  }
#ifdef MEDIAPLAYER_DEBUG_BRIDGE
  if (parser.isSet(debug_bridge_option)) {
    // files/ on Android ($XDG_DATA_HOME/QtProject/<name>/ elsewhere): after
    // --scratch, which renames the app.
    QFile file(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
        QStringLiteral("/debug-bridge.token"));
    const QString token = file.open(QIODevice::ReadOnly)
                              ? QString::fromUtf8(file.readAll()).trimmed()
                              : QString();
    BridgeServer::setDebugOverride(BridgeServer::kDebugPort, token);
    if (BridgeServer::debugOverride()) {
      qInfo("bridge: debug bridge on 127.0.0.1:%d", BridgeServer::kDebugPort);
    } else {
      qWarning("bridge: debug bridge off: %s %s", qPrintable(file.fileName()),
               token.isEmpty() ? "is missing or empty"
                               : "holds a token under 16 characters");
    }
  }
#endif

  // The thumbnails (image://thumb/…): made before the engine, so it outlives
  // QML's last request; the provider and each response share it.
  // The settings panel's choices (Preferences): C++ reads them through
  // instance(), QML through the singleton, the same object.
  Preferences preferences(nullptr);
  const auto thumbs = std::make_shared<ThumbService>();
  // Its pages compressed or plain, as the settings say, switched live.
  thumbs->setCompress(preferences.compressThumbs());
  QObject::connect(&preferences, &Preferences::compressThumbsChanged,
                   thumbs.get(), [&preferences, &thumbs = *thumbs] {
                     thumbs.setCompress(preferences.compressThumbs());
                   });
  // The home screen's media (HomeFeed finds it), walked when it asks; made
  // before the engine, so it outlives the feed.
  // The app's database (media.db): what the walks find, for the drawer's
  // sort. Made before the index, which writes into it, so it outlives it.
  MediaDb media_db(MediaDb::defaultPath());
  MediaIndex media_index(MediaIndex::rootsIn(FileBrowser::storagePath()));
  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("thumb"), new ThumbProvider(thumbs));
  QObject::connect(&engine, &QQmlApplicationEngine::quit, &app,
                   &QGuiApplication::quit);
  // The texts in the language of the settings (Preferences::language),
  // before the QML loads; switched live, the engine retranslating.
  const AppTranslator translator(preferences, engine);

  QUrl source;
  if (!parser.positionalArguments().isEmpty()) {
    source = QUrl::fromUserInput(parser.positionalArguments().at(0),
                                 QDir::currentPath());
  } else {
    source = OpenWith::startUrl();  // Another app's "Open with".
  }

  engine.setInitialProperties(
      {{"source", source}, {"browse", parser.isSet(browse_option)}});
  engine.loadFromModule("MediaPlayer", "Main");
  // Android's performance hints for the window's frames.
  if (!engine.rootObjects().isEmpty()) {
    if (auto* window =
            qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst())) {
      new FrameHint(window);  // The window's child: it goes with it.
    }
  }

  return app.exec();
}

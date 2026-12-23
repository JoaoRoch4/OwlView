// SPDX-License-Identifier: BSD-3-Clause

#include "devoptions.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>

#include "applogcalls.h"

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif
#include <QFile>
#include <QRandomGenerator>
#include <QStandardPaths>

#include "bridgeserver.h"
#include "serveraddresses.h"

namespace owl::core {

DevOptions DevOptions::parse(const QStringList& arguments) {
  // The texts keep main()'s translation context, where they were written.
  QCommandLineParser parser;
  // The app's name (OwlView since 2026-11-28), not translated.
  parser.setApplicationDescription(QStringLiteral("OwlView"));
  parser.addHelpOption();
  parser.addVersionOption();
  parser.addPositionalArgument(
      "url", QCoreApplication::translate("main", "The URL(s) to open."));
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
  // The debug bridge (docs/superpowers/specs/2026-11-18-ponte-de-debug-
  // design.md), in every app since 2026-12-14 (the user: "Coloca o server
  // de debug em todas as versões"): its token is the file adb wrote into the
  // app's own folder (run-as, the debuggable apps), which no other app can
  // write, or else one the app draws, which the shell reads by dumpsys
  // (BridgeService.kt): the activity is exported, so a token in the intent
  // would let any app in. A listener of its own, on this app's port
  // (BridgeServer::kDebugPort: each app's apart), whatever the settings say
  // of the script's.
  const QCommandLineOption debug_bridge_option(
      "debug-bridge",
      QCoreApplication::translate(
          "main",
          "Answer /debug/* on %1, with the token in the app's "
          "debug-bridge.token.")
          .arg(QStringLiteral(OWL_BRIDGE_HOST ":") +
               QString::number(
                   owl::connection::bridge::BridgeServer::kDebugPort)));
  parser.addOption(debug_bridge_option);
  parser.process(arguments);

  DevOptions options;
  if (!parser.positionalArguments().isEmpty()) {
    options.source = QUrl::fromUserInput(parser.positionalArguments().at(0),
                                         QDir::currentPath());
  }
  options.browse = parser.isSet(browse_option);
  options.scratch = parser.isSet(scratch_option);
  options.sw_decode = parser.isSet(sw_decode_option);
  if (parser.isSet(rhi_option)) {
    options.rhi = parser.value(rhi_option);
  }
  options.debug_bridge = parser.isSet(debug_bridge_option);
  return options;
}

QStringList DevOptions::appArguments() {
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
  return arguments;
}

void DevOptions::apply() const {
  if (!rhi.isEmpty()) {
    qputenv("QSG_RHI_BACKEND", rhi.toUtf8());
  }
  if (sw_decode) {
    // Set but empty: Qt's FFmpeg backend then uses no hardware device.
    qputenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES", "");
  }
  if (scratch) {
    // QSettings (PlaylistModel, PlayerSession) files are per application name.
    QCoreApplication::setApplicationName("MediaPlayer Scratch");
  }
  if (debug_bridge) {
    // files/ on Android ($XDG_DATA_HOME/Rocha/<name>/ elsewhere): after
    // --scratch, which renames the app.
    QFile file(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
        QStringLiteral("/debug-bridge.token"));
    const QString written = file.open(QIODevice::ReadOnly)
                                ? QString::fromUtf8(file.readAll()).trimmed()
                                : QString();
    // None written (the release app has no run-as): a token of the app's
    // own, kept in memory only (nothing written on the GUI thread), new each
    // run; the shell reads it by dumpsys.
    const QString token = written.isEmpty() ? drawToken() : written;
    owl::connection::bridge::BridgeServer::setDebugOverride(
        owl::connection::bridge::BridgeServer::kDebugPort, token);
    if (owl::connection::bridge::BridgeServer::debugOverride()) {
      owl::core::applog::info(
          owl::core::applog::kCore, "bridge: debug bridge on {}:{}",
          OWL_BRIDGE_HOST, owl::connection::bridge::BridgeServer::kDebugPort);
    } else {
      owl::core::applog::warning(
          owl::core::applog::kCore, "bridge: debug bridge off: {} {}",
          file.fileName(),
          token.isEmpty() ? "is missing or empty"
                          : "holds a token under 16 characters");
    }
  }
}

QString DevOptions::drawToken() {
  // Letters and digits, without the ones mistaken for each other (0 O 1 l
  // I), as the script's token.
  static constexpr char kAlphabet[] =
      "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  constexpr int kLength = 24;
  QString token;
  token.reserve(kLength);
  for (int i = 0; i < kLength; ++i) {
    token.append(QLatin1Char(kAlphabet[QRandomGenerator::system()->bounded(
        int(sizeof(kAlphabet) - 1))]));
  }
  return token;
}

}  // namespace owl::core

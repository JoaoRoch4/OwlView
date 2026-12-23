// SPDX-License-Identifier: BSD-3-Clause

#include "devoptions.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

#include "bridgeserver.h"
#include "localaddress.h"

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
  // de debug em todas as versões"), for this run; the settings have a switch
  // that stays. Its token is drawn, and the shell reads it by dumpsys: the
  // activity is exported, so one in the intent would let any app in.
  const QCommandLineOption debug_bridge_option(
      "debug-bridge",
      QCoreApplication::translate(
          "main",
          "Answer /debug/* in this run; dumpsys gives the address and the "
          "token."));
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
    // At 127.0.0.1, which is all that adb forward reaches: this way of
    // switching it on is a computer's. The port and the token are read by
    // dumpsys (tools/debug-bridge.sh).
    owl::connection::bridge::BridgeServer::setDebugOverride(drawSecret());
  }
}

}  // namespace owl::core

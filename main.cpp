// Copyright (C) 2021 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QMediaFormat>
#include <QMimeType>
#include <QQmlApplicationEngine>
#include <algorithm>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

using namespace Qt::Literals::StringLiterals;

struct NameFilters {
  QStringList filters;
  int preferred = 0;
};

static NameFilters nameFilters() {
  QStringList result;
  QString preferredFilter;
  const auto formats =
      QMediaFormat().supportedFileFormats(QMediaFormat::Decode);
  for (qsizetype m = 0, size = formats.size(); m < size; ++m) {
    const auto format = formats.at(m);
    QMediaFormat mediaFormat(format);
    const QMimeType mimeType = mediaFormat.mimeType();
    if (mimeType.isValid()) {
      QString filter = QMediaFormat::fileFormatDescription(format) + " ("_L1;
      const auto suffixes = mimeType.suffixes();
      for (qsizetype i = 0, size = suffixes.size(); i < size; ++i) {
        if (i) filter += u' ';
        filter += "*."_L1 + suffixes.at(i);
      }
      filter += u')';
      result.append(filter);
      if (mimeType.name() == "video/mp4"_L1) preferredFilter = filter;
    }
  }
  std::sort(result.begin(), result.end());
  const int preferred =
      preferredFilter.isEmpty() ? 0 : int(result.indexOf(preferredFilter));
  return {result, preferred};
}

int main(int argc, char* argv[]) {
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
  parser.addOptions({rhi_option, sw_decode_option, scratch_option});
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

  QQmlApplicationEngine engine;
  QObject::connect(&engine, &QQmlApplicationEngine::quit, &app,
                   &QGuiApplication::quit);

  QUrl source;
  if (!parser.positionalArguments().isEmpty())
    source = QUrl::fromUserInput(parser.positionalArguments().at(0),
                                 QDir::currentPath());

  const auto filters = nameFilters();
  QVariantMap initialProperties{{"source", source},
                                {"nameFilters", filters.filters},
                                {"selectedNameFilter", filters.preferred}};

  engine.setInitialProperties(initialProperties);
  engine.loadFromModule("MediaPlayer", "Main");

  return app.exec();
}

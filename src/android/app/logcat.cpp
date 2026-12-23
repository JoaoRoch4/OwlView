// SPDX-License-Identifier: BSD-3-Clause

#include "logcat.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QCoreApplication>
#include <QEventLoop>
#include <QLatin1StringView>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <algorithm>
#include <array>
#include <optional>
#include <source_location>
#include <utility>

#include "applog.h"
#include "applogcalls.h"
#include "categories.h"
#include "pathaddresses.h"

namespace owl::android::app {

namespace {

using owl::log::Level;

/** logcat's letters and the app's levels. */
constexpr auto kLetters = std::to_array<std::pair<char, Level>>({
    {'V', Level::kTrace},
    {'D', Level::kDebug},
    {'I', Level::kInfo},
    {'W', Level::kWarning},
    {'E', Level::kError},
    {'F', Level::kError},
    {'A', Level::kError},
});

/** Preferences::logLevel's names as logcat's filters. */
constexpr auto kFilters =
    std::to_array<std::pair<QLatin1StringView, QLatin1StringView>>({
        {QLatin1StringView("debug"), QLatin1StringView("*:V")},
        {QLatin1StringView("info"), QLatin1StringView("*:I")},
        {QLatin1StringView("warning"), QLatin1StringView("*:W")},
        {QLatin1StringView("error"), QLatin1StringView("*:E")},
    });

/** How long logcat may take to dump or to end. */
constexpr int kEndMs = 5000;

QString pidOption() {
  return QStringLiteral("--pid=%1").arg(QCoreApplication::applicationPid());
}

void take(QByteArrayView text) {
  const std::optional<Logcat::Line> line = Logcat::parse(text);
  if (!line || Logcat::isQts(line->tag)) return;
  owl::core::applog::AppLog::instance().logger().forward(
      owl::core::applog::kLogcat, line->level,
      line->tag + QStringLiteral(": ") + line->message,
      std::source_location::current());
}

/** The thread's work: the process's lines until quit() or its end. */
void follow(const QString& program, const QStringList& arguments) {
  QEventLoop loop;
  QProcess logcat;
  QObject::connect(&logcat, &QProcess::readyReadStandardOutput, &loop,
                   [&logcat] {
                     const owl::async::Busy busy("read logcat");
                     while (logcat.canReadLine()) take(logcat.readLine());
                   });
  QObject::connect(&logcat, &QProcess::finished, &loop, &QEventLoop::quit);
  QObject::connect(&logcat, &QProcess::errorOccurred, &loop,
                   [&logcat, &loop](QProcess::ProcessError error) {
                     if (error != QProcess::FailedToStart) return;
                     owl::core::applog::warning(owl::core::applog::kAndroid,
                                                "logcat didn't start: {}",
                                                logcat.errorString());
                     // Queued: start() may say it before the loop runs.
                     QMetaObject::invokeMethod(&loop, &QEventLoop::quit,
                                               Qt::QueuedConnection);
                   });
  logcat.start(program, arguments, QIODevice::ReadOnly);
  // The holder's end quits it (owl::async::thread<QThread>::finish()), even
  // when that came before this line.
  loop.exec();
  logcat.disconnect();
  if (logcat.state() == QProcess::NotRunning) return;
  logcat.kill();
  logcat.waitForFinished(kEndMs);
}

}  // namespace

QString Logcat::defaultProgram() {
#ifdef Q_OS_ANDROID
  return QStringLiteral(OWL_LOGCAT);
#else
  return {};
#endif
}

Logcat::Logcat(QString program, QStringList arguments)
    : program_(std::move(program)), arguments_(std::move(arguments)) {}

void Logcat::setLevel(const QString& level) {
  if (level == level_) return;
  level_ = level;
  stop();
  const auto* const filter =
      std::ranges::find(kFilters, level, [](const auto& f) { return f.first; });
  if (program_.isEmpty() || filter == kFilters.end()) return;
  QStringList arguments = arguments_;
  if (arguments.isEmpty()) {
    arguments = {pidOption(), QStringLiteral("-v"), QStringLiteral("brief")};
    // The first time, what Android already kept of this run too.
    if (read_before_) arguments << QStringLiteral("-T") << QStringLiteral("1");
    arguments << QString(filter->second);
  }
  read_before_ = true;
  thread_ = owl::async::thread<QThread>::create(
      "logcat",
      [program = program_, arguments] { follow(program, arguments); });
  thread_->start();
}

void Logcat::stop() { thread_.reset(); }

std::optional<Logcat::Line> Logcat::parse(QByteArrayView line) {
  line = line.trimmed();
  if (line.size() < 3 || line[1] != '/') return std::nullopt;
  const auto* const letter = std::ranges::find(
      kLetters, line[0], [](const auto& l) { return l.first; });
  // "Tag( 1234): message"; a tag may hold parentheses, so the last one
  // before the first "): ".
  const qsizetype close = line.indexOf("):");
  const qsizetype open = close < 0 ? -1 : line.first(close).lastIndexOf('(');
  if (letter == kLetters.end() || open < 2) return std::nullopt;
  return Line{letter->second,
              QString::fromUtf8(line.sliced(2, open - 2).trimmed()),
              QString::fromUtf8(line.sliced(close + 2).trimmed())};
}

bool Logcat::isQts(const QString& tag) {
  constexpr std::array kNames{QLatin1StringView("qml"), QLatin1StringView("js"),
                              QLatin1StringView("default"),
                              QLatin1StringView("Qt")};
  // Qt's Android handler writes a tag's spaces as underscores.
  const QString app = QCoreApplication::applicationName();
  return tag == app || tag == QString(app).replace(u' ', u'_') ||
         tag.startsWith(QLatin1StringView("qt.")) ||
         tag.startsWith(QLatin1StringView("owl.")) ||
         std::ranges::find(kNames, tag) != kNames.end();
}

QByteArray Logcat::dump() {
  const QString program = defaultProgram();
  if (program.isEmpty()) return {};
  QProcess logcat;
  logcat.start(program,
               {pidOption(), QStringLiteral("-d"), QStringLiteral("-v"),
                QStringLiteral("threadtime"), QStringLiteral("-t"),
                QStringLiteral("5000")},
               QIODevice::ReadOnly);
  if (!logcat.waitForFinished(kEndMs)) logcat.kill();
  return logcat.readAllStandardOutput();
}

}  // namespace owl::android::app

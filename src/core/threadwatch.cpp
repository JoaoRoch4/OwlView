// SPDX-License-Identifier: BSD-3-Clause

#include "threadwatch.h"

#include <owl/async/registry.h>

#include <QString>
#include <QStringList>
#include <chrono>
#include <string>
#include <string_view>

#include "applogcalls.h"
#include "categories.h"
#include "stacktext.h"

namespace owl::core {

namespace {

/** The GUI thread's: past this a tap is felt late. */
constexpr std::chrono::milliseconds kGuiLimit{1000};
/** The threads that serve the watch itself, up to the end. */
constexpr std::string_view kGui = "gui";
constexpr std::string_view kLog = "log";
/** Android's own main thread (MainThread), which outlives the app's main(). */
constexpr std::string_view kAndroid = "android";

}  // namespace

ThreadWatch::ThreadWatch(Where where)
    : where_(where),
      gui_(kGui, kGuiLimit),
      dog_(owl::async::Watchdog::Listener::bind<&ThreadWatch::hear>(*this)) {}

ThreadWatch::~ThreadWatch() {
  dog_.stop();
  for (const owl::async::ThreadInfo& thread : owl::async::threads()) {
    if (thread.name == kGui || thread.name == kLog || thread.name == kAndroid) {
      continue;
    }
    applog::warning(applog::kCore, "threads: {} ({}) outlived the app{}",
                    thread.name, owl::async::kind_name(thread.kind),
                    thread.busy ? ", at: " + thread.what : std::string());
  }
}

void ThreadWatch::hear(const owl::async::Report& report) {
  const owl::async::ThreadInfo& thread = report.thread;
  if (report.what == owl::async::Report::What::kStalled) {
    applog::warning(applog::kCore,
                    "threads: {} ({}, tid {}) has been at \"{}\" for {} ms, "
                    "the last {} with no heartbeat",
                    thread.name, owl::async::kind_name(thread.kind), thread.id,
                    thread.what, thread.working.count(), thread.silent.count());
    if (const QString at = where_ ? where_(thread.name) : QString();
        !at.isEmpty()) {
      applog::warning(applog::kCore, "threads: {} is in\n{}", thread.name, at);
    }
    // The debuggable apps tell the functions it is stuck in (the user,
    // 2026-12-27: "para o próprio app gerar uma call stack").
    if (const QStringList stack = profiler::stackText(thread.id);
        !stack.isEmpty()) {
      applog::warning(applog::kCore, "threads: the call stack of {}",
                      stack.join(QLatin1Char('\n')));
    }
  } else {
    applog::warning(applog::kCore,
                    "threads: {} goes on after \"{}\", {} ms or more",
                    thread.name, thread.what, thread.working.count());
  }
}

QString ThreadWatch::list() {
  QStringList lines;
  for (const owl::async::ThreadInfo& thread : owl::async::threads()) {
    const std::string_view kind = owl::async::kind_name(thread.kind);
    QString line =
        QStringLiteral("%1  %2  tid %3, up %4 s")
            .arg(QString::fromStdString(thread.name),
                 QString::fromUtf8(kind.data(),
                                   static_cast<qsizetype>(kind.size())))
            .arg(thread.id)
            .arg(thread.alive.count() / 1000);
    line += thread.busy
                ? QStringLiteral(", at \"%1\" for %2 ms, beat %3 ms ago")
                      .arg(QString::fromStdString(thread.what))
                      .arg(thread.working.count())
                      .arg(thread.silent.count())
                : QStringLiteral(", idle");
    if (thread.asked) line += QStringLiteral(", asked to end");
    lines.append(line);
  }
  return lines.join(QLatin1Char('\n'));
}

}  // namespace owl::core

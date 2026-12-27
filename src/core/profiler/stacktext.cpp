// SPDX-License-Identifier: BSD-3-Clause

#include "stacktext.h"

#include <owl/async/registry.h>

#include <QString>
#include <QStringList>
#include <string>

#include "calltree.h"
#include "profiler_build.h"
#include "sampler.h"
#include "symbols.h"

namespace owl::core::profiler {

namespace {

QStringList textOf(Recording recording) {
  nameThreads(recording);
  Symbols symbols;
  QStringList lines;
  for (const std::string& line : stackLines(recording, symbols)) {
    lines.append(QString::fromStdString(line));
  }
  return lines;
}

}  // namespace

QStringList stackText() {
  if constexpr (kBuiltIn) {
    return textOf(Sampler::stacks());
  } else {
    return {};
  }
}

QStringList stackText(std::int64_t thread) {
  if constexpr (kBuiltIn) {
    return textOf(Sampler::stackOf(static_cast<int>(thread)));
  } else {
    return {};
  }
}

void nameThreads(Recording& recording) {
  for (const owl::async::ThreadInfo& thread : owl::async::threads()) {
    const auto found = recording.threads.find(static_cast<int>(thread.id));
    if (found != recording.threads.end()) found->second = thread.name;
  }
}

}  // namespace owl::core::profiler

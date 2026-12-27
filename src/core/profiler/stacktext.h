// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_CORE_PROFILER_STACKTEXT_H
#define OWL_CORE_PROFILER_STACKTEXT_H

#include <QStringList>
#include <cstdint>

namespace owl::core::profiler {

struct Recording;

/**
 * Every thread's call stack now, a line per thread and, two spaces in, a line
 * per function, the innermost first; empty in a build without the profiler.
 * It waits for the threads and reads the libraries' files: the better part of
 * a second.
 */
QStringList stackText();
/** One thread's, by its system id. */
QStringList stackText(std::int64_t thread);

/**
 * The names the app gave its threads (owl::async) in place of the system's,
 * cut at 15 letters.
 */
void nameThreads(Recording& recording);

}  // namespace owl::core::profiler

#endif  // OWL_CORE_PROFILER_STACKTEXT_H

// SPDX-License-Identifier: BSD-3-Clause

/**
 * @file
 * The log's thread (owl-stl) in a page, which has one thread: a line is
 * delivered as it is written. In place of owl-stl's
 * src/external/qt/log/logthread.cpp.
 */

#include "owl/external/qt/log/logthread.h"

namespace owl::external::qt::log {

LogThread::LogThread(Sink target, std::chrono::milliseconds linger)
    : target_(target), linger_(linger) {}
LogThread::~LogThread() = default;

bool LogThread::running() const { return false; }
void LogThread::stop() {}
void LogThread::close() {}
void LogThread::flush() {}
void LogThread::push(const Record& record) { target_(record); }

}  // namespace owl::external::qt::log

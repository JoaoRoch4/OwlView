// SPDX-License-Identifier: BSD-3-Clause

#ifndef THREADSAFETY_H
#define THREADSAFETY_H

#include <owl/async/threadsafety.h>
#include <owl/external/qt/async/mutex.h>

#include <QThread>

/**
 * @file
 * Clang's thread-safety analysis (the user, 2026-12-04: "analisa e aplica
 * os atributos"): a member declared OWL_GUARDED_BY(mutex_) and touched
 * without that owl::core::Mutex held, through an owl::core::MutexLocker, is a
 * compile error (-Werror=thread-safety, cmake/threadsafety.cmake). The macros
 * and the locks are owl-stl's since 0.1.83 (the user, 2026-12-22:
 * "owl::async::mutex<QThread> qmutex;"): a thread kept waiting for one is
 * named by the threads' watchdog.
 */

namespace owl::core {

/** The app's lock: a QMutex to Qt (a QWaitCondition waits on it). */
using Mutex = owl::async::mutex<QThread>;

/** Holds a Mutex from its construction to the end of the scope. */
using MutexLocker = owl::async::lock<Mutex>;

}  // namespace owl::core

#endif  // THREADSAFETY_H

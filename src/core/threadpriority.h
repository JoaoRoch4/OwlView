// SPDX-License-Identifier: BSD-3-Clause

#ifndef THREADPRIORITY_H
#define THREADPRIORITY_H

#include <sys/resource.h>

namespace owl::core {

/** Android's THREAD_PRIORITY_BACKGROUND, and the default. */
inline constexpr int kBackgroundNice = 10;
inline constexpr int kNormalNice = 0;

/**
 * The calling thread's nice. On Linux setpriority(PRIO_PROCESS, 0, …)
 * applies to the calling thread alone, and the threads and processes it
 * creates afterwards inherit it: call it only on threads of their own (never
 * a shared or interactive pool's). Going back up (a lower nice) is allowed
 * down to 20 - RLIMIT_NICE: 40 for an app (Termux's, 2026-12-27), so to 0.
 */
inline void setThisThreadNice(int nice) { setpriority(PRIO_PROCESS, 0, nice); }

/**
 * The calling thread as background work: kBackgroundNice. QThread::
 * LowPriority does nothing on Linux (SCHED_OTHER has one static priority),
 * so the thumbnails' decoder competed with the GUI and render threads on
 * equal terms while a list scrolled. First thing on the thread.
 */
inline void lowerThisThread() { setThisThreadNice(kBackgroundNice); }

}  // namespace owl::core

#endif  // THREADPRIORITY_H

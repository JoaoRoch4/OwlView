// SPDX-License-Identifier: BSD-3-Clause

#ifndef THREADPRIORITY_H
#define THREADPRIORITY_H

#include <sys/resource.h>

namespace owl::core {

/**
 * The calling thread as background work: nice 10, Android's
 * THREAD_PRIORITY_BACKGROUND. QThread::LowPriority does nothing on Linux
 * (SCHED_OTHER has one static priority), so the thumbnails' decoder competed
 * with the GUI and render threads on equal terms while a list scrolled. On
 * Linux setpriority(PRIO_PROCESS, 0, …) applies to the calling thread alone,
 * and the threads it creates afterwards inherit it: call it only on threads
 * of their own (never a shared or interactive pool's), first thing.
 */
inline void lowerThisThread() {
  constexpr int kBackgroundNice = 10;
  setpriority(PRIO_PROCESS, 0, kBackgroundNice);
}

}  // namespace owl::core

#endif  // THREADPRIORITY_H

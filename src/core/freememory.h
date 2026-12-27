// SPDX-License-Identifier: BSD-3-Clause
#ifndef FREEMEMORY_H
#define FREEMEMORY_H

#include <QString>
#include <QtTypes>
#include <string_view>

/**
 * @file
 * The memory Android has free, for Prioritize downloads' rule, and whether
 * Android 17's memory limiter killed the app's last run.
 */
namespace owl::core {

/** ActivityManager.MemoryInfo's two numbers, in bytes. */
struct MemoryNow {
  qint64 available = 0; /**< availMem. */
  qint64 threshold = 0; /**< Low memory below it. */
};

/** Now: DeviceInfo.memoryNow() on Android; /proc/meminfo's MemAvailable
 * elsewhere, with no threshold. */
MemoryNow memoryNow();

/** MemAvailable of /proc/meminfo's text, in bytes; 0 without the line. */
qint64 memAvailableFromMeminfo(std::string_view meminfo);

/** Whether an ApplicationExitInfo (reason, description) is the memory
 * limiter's: REASON_MEMORY_LIMITER (17) on 37.2, REASON_OTHER (13) with
 * "MemoryLimiter" in the description on 37 and 37.1. */
bool isMemoryLimiterExit(int reason, const QString& description);

/** The description of the app's last exit when the memory limiter caused it
 * (DeviceInfo.lastExit()); empty otherwise and off Android. */
QString lastMemoryLimiterExit();

}  // namespace owl::core

#endif  // FREEMEMORY_H

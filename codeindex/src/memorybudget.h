// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_MEMORYBUDGET_H
#define CODEINDEX_MEMORYBUDGET_H

#include <cstdint>

namespace codeindex {

/**
 * The memory the system can still give, in kB: `MemAvailable` from
 * `/proc/meminfo`. -1 when it can't be read. On the phone, Android's lmkd
 * kills Termux (and the container with it) when this runs out.
 */
std::int64_t availableKb();

/**
 * How many units to parse at once: `jobs`, but never more than 3 nor more
 * than one per 700 MB available, and at least 1. When the memory is unknown
 * (`availKb` < 0), `jobs` between 1 and 3.
 */
int readersFor(int jobs, std::int64_t availKb);

/** Whether there is room to start one more parse: 400 MB, or unknown. */
bool roomForAnother(std::int64_t availKb);

}  // namespace codeindex

#endif  // CODEINDEX_MEMORYBUDGET_H

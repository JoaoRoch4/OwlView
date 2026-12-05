// SPDX-License-Identifier: BSD-3-Clause

#include "memorybudget.h"

#include <algorithm>
#include <fstream>
#include <string>

namespace codeindex {
namespace {

constexpr std::int64_t kPerReaderKb = 700 * 1024;
constexpr std::int64_t kRoomKb = 400 * 1024;
constexpr int kMostReaders = 3;

}  // namespace

std::int64_t availableKb() {
  std::ifstream meminfo("/proc/meminfo");
  std::string key;
  std::int64_t kb = 0;
  std::string unit;
  while (meminfo >> key >> kb >> unit) {
    if (key == "MemAvailable:") return kb;
  }
  return -1;
}

int readersFor(int jobs, std::int64_t availKb) {
  if (availKb < 0) return std::clamp(jobs, 1, kMostReaders);
  const std::int64_t fit = availKb / kPerReaderKb;
  return static_cast<int>(std::max<std::int64_t>(
      1, std::min<std::int64_t>({jobs, kMostReaders, fit})));
}

bool roomForAnother(std::int64_t availKb) {
  return availKb < 0 || availKb >= kRoomKb;
}

}  // namespace codeindex

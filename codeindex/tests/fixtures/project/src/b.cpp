// SPDX-License-Identifier: BSD-3-Clause

// The second unit: a caller of A, with the standard library's heavy headers
// so its parse lasts long enough for test_index.py to interrupt it, and to
// prove the index reads a unit that includes them.

#include <chrono>
#include <filesystem>
#include <format>
#include <map>
#include <ranges>
#include <regex>
#include <string>
#include <vector>

#include "a.h"

/** Calls A. */
int callA() {
  A a;
  a.run();
  return a.count();
}

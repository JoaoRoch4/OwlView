// SPDX-License-Identifier: BSD-3-Clause

// The C++ standard library, nearly whole, for the app's precompiled header
// (CMakeLists.txt; the user's request of 2026-11-20: "e os cabeçalhos do
// C++"): parsed once for every block instead of in whichever block includes
// them. Not <iostream>: it puts a static initializer in every file that
// includes it. The newer ones only where the library has them (libc++ 21 of
// the NDK and Termux, and the X11 cloud build's libstdc++, differ).
#pragma once

// Each header is there for the PCH, not for this file.
// IWYU pragma: begin_exports

// Containers and views.
#include <array>
#include <bitset>
#include <deque>
#include <forward_list>
#include <list>
#include <map>
#include <queue>
#include <set>
#include <span>
#include <stack>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Utilities and types.
#include <any>
#include <bit>
#include <compare>
#include <concepts>
#include <expected>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <ranges>
#include <ratio>
#include <source_location>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <variant>
#include <version>

// Algorithms and numbers.
#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <random>

// Strings and text.
#include <charconv>
#include <format>
#include <regex>
#include <string>
#include <string_view>

// Streams (no <iostream>).
#include <fstream>
#include <iomanip>
#include <istream>
#include <ostream>
#include <sstream>

// Time, threads and errors.
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <filesystem>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <stop_token>
#include <system_error>
#include <thread>

// C's, through C++.
#include <cassert>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

// Newer: only where the library has them.
#if __has_include(<flat_map>)
#include <flat_map>
#endif
#if __has_include(<mdspan>)
#include <mdspan>
#endif
#if __has_include(<print>)
#include <print>
#endif
// IWYU pragma: end_exports

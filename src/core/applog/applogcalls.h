// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_CORE_APPLOG_APPLOGCALLS_H
#define OWL_CORE_APPLOG_APPLOGCALLS_H

#include <owl/log/format.h>

#include <type_traits>
#include <utility>

#include "applog.h"
#include "categories.h"

/**
 * @file
 * How the app's code logs: templates, the format checked when the app
 * compiles and the call's place kept, as owl::log's (the user, 2026-12-14:
 * "com templates e nível dinâmico em tempo de execução, sem macros"):
 *
 *   owl::core::applog::info(owl::core::applog::kMedia, "thumbs: {} pages", n);
 */

namespace owl::core::applog {

template <class... Args>
using Format = owl::log::Format<std::type_identity_t<Args>...>;

template <class... Args>
void trace(const Category& category, Format<Args...> format, Args&&... args) {
  AppLog::instance().logger().trace(category, format,
                                    std::forward<Args>(args)...);
}
template <class... Args>
void debug(const Category& category, Format<Args...> format, Args&&... args) {
  AppLog::instance().logger().debug(category, format,
                                    std::forward<Args>(args)...);
}
template <class... Args>
void info(const Category& category, Format<Args...> format, Args&&... args) {
  AppLog::instance().logger().info(category, format,
                                   std::forward<Args>(args)...);
}
template <class... Args>
void warning(const Category& category, Format<Args...> format, Args&&... args) {
  AppLog::instance().logger().warning(category, format,
                                      std::forward<Args>(args)...);
}
template <class... Args>
void error(const Category& category, Format<Args...> format, Args&&... args) {
  AppLog::instance().logger().error(category, format,
                                    std::forward<Args>(args)...);
}

}  // namespace owl::core::applog

#endif  // OWL_CORE_APPLOG_APPLOGCALLS_H

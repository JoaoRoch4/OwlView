// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_METATYPES_H
#define CODEINDEX_METATYPES_H

#include <filesystem>
#include <vector>

#include "records.h"

namespace codeindex {

/** What moc saw in the app: its classes and their Qt members. */
struct QtRows {
  std::vector<QtTypeRow> types;
  std::vector<QtMemberRow> members;
};

/**
 * Reads moc's `<target>_metatypes.json` (from the app's `meta_types/`). A
 * class's file is `src/<inputFile>` when that exists under `root`, else the
 * first file of that name deeper in `src/`, else empty; its QML name is its
 * `QML.Element` (`auto` is the class name). Throws `std::runtime_error` when
 * the file can't be read or isn't moc's JSON.
 */
QtRows readMetatypes(const std::filesystem::path& json,
                     const std::filesystem::path& root);

}  // namespace codeindex

#endif  // CODEINDEX_METATYPES_H

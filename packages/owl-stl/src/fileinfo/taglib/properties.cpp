// SPDX-License-Identifier: BSD-3-Clause

#include "properties.h"

#include <taglib/fileref.h>
#include <taglib/tfile.h>
#include <taglib/tpropertymap.h>
#include <taglib/tstring.h>
#include <taglib/tstringlist.h>

namespace stl::fileinfo::taglib {

/**
 * Without the audio properties: only the tags are wanted, and reading the
 * stream's length can walk a whole file. TagLib's String to UTF-8 by
 * to8Bit(true), as the OwlView writes them.
 */
std::optional<Properties> properties(std::string_view path) {
  const std::string name(path);
  const TagLib::FileRef ref(name.c_str(), /*readAudioProperties=*/false);
  if (ref.isNull() || !ref.file()->isValid()) return std::nullopt;
  const TagLib::PropertyMap map = ref.file()->properties();
  Properties out;
  for (const auto& [key, values] : map) {
    std::vector<std::string>& texts = out[key.to8Bit(true)];
    for (const TagLib::String& value : values) {
      texts.push_back(value.to8Bit(true));
    }
  }
  return out;
}

std::optional<std::string> first(const Properties& properties,
                                 std::string_view key) {
  const auto found = properties.find(key);
  if (found == properties.end() || found->second.empty() ||
      found->second.front().empty()) {
    return std::nullopt;
  }
  return found->second.front();
}

}  // namespace stl::fileinfo::taglib

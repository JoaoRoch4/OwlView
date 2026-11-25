// SPDX-License-Identifier: BSD-3-Clause

#include "tagfile.h"

TagFormat tagFormatOf(const QString&) { return TagFormat::kNone; }

bool writeTags(const QString&, const PostInfo&) { return false; }

std::optional<PostInfo> readTags(const QString&) { return std::nullopt; }

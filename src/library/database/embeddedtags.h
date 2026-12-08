// SPDX-License-Identifier: BSD-3-Clause

#ifndef EMBEDDEDTAGS_H
#define EMBEDDEDTAGS_H

#include <QList>
#include <QString>
#include <optional>

#include "posttags.h"

namespace owl::library::database {

/**
 * The tags kept inside the file at path, as the media.db keeps them: read
 * by owl-stl's one reader (stl::fileinfo::readTags()), each namespace into
 * PostTag::ns (empty for a general tag). None when the file keeps no tags or
 * can't be read. MediaIndex's tag reader in the app; a function of its own,
 * so only what reads files links owl-stl::fileinfo (and its FFmpeg).
 */
std::optional<QList<owl::library::post::PostTag>> embeddedTags(
    const QString& path);

}  // namespace owl::library::database

#endif  // EMBEDDEDTAGS_H

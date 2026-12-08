// SPDX-License-Identifier: BSD-3-Clause

#ifndef FILETAGS_H
#define FILETAGS_H

#include <QList>
#include <QString>

#include "posttags.h"

namespace owl::library::database {

/**
 * The tags inside the file at path, as the one reader reads them
 * (stl::fileinfo::readTags(), owl-stl): what writeTags() put there, and
 * what another app wrote in the same places. Empty when it keeps none or
 * can't be read. MediaIndex's tag reader (main() hands it over), apart
 * from the index so that only the app and the tests that read files link
 * owl-stl::fileinfo and its FFmpeg.
 */
QList<owl::library::post::PostTag> readFileTags(const QString& path);

}  // namespace owl::library::database

#endif  // FILETAGS_H

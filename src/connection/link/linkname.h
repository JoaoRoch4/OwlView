// SPDX-License-Identifier: BSD-3-Clause

#ifndef LINKNAME_H
#define LINKNAME_H

#include <QString>
#include <QUrl>

namespace owl::connection::link {

/**
 * The file name a web link names: its download_filename or filename query
 * item (rule34video's get_file links: .../3127200_1080p.mp4/?…&
 * download_filename=goddess-…_1080p.mp4), else the last segment of its path
 * that isn't empty (that same path ends in "/"), decoded; empty when it names
 * none. Only a name, never a folder: a query's "../x.mp4" is "x.mp4".
 */
QString linkFileName(const QUrl& link);

/**
 * name with the characters Android's shared storage refuses in a file name
 * (backslash, / : * ? " < > |) turned into _: a download's name taken from
 * its link.
 */
QString storageSafeName(QString name);

}  // namespace owl::connection::link

#endif  // LINKNAME_H

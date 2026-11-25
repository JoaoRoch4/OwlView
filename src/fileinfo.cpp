// SPDX-License-Identifier: BSD-3-Clause

#include "fileinfo.h"

FileInfo::FileInfo(QObject* parent) : Info(parent) {}

void FileInfo::setDurationMs(qint64) {}

QList<InfoSection> FileInfo::gather(const QUrl&) { return {}; }

#include "moc_fileinfo.cpp"  // IWYU pragma: keep

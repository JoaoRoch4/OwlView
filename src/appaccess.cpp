// SPDX-License-Identifier: BSD-3-Clause

#include "appaccess.h"

AppAccess::AppAccess(QObject* parent) : QObject(parent) {}

void AppAccess::request(const QString& /*key*/) {}

void AppAccess::refresh() {}

#include "moc_appaccess.cpp"  // IWYU pragma: keep

// SPDX-License-Identifier: BSD-3-Clause

#include "info.h"

Info::Info(QObject* parent) : QObject(parent) {}

Info::~Info() = default;

void Info::setUrl(const QUrl&) {}

void Info::refresh() {}

void Info::publish(int, const QList<InfoSection>&) {}

#include "moc_info.cpp"  // IWYU pragma: keep

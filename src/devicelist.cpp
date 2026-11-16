// SPDX-License-Identifier: BSD-3-Clause

#include "devicelist.h"

#include "mediaindex.h"

DeviceList::DeviceList(QObject* parent) : MediaList(parent) {}

void DeviceList::setIndex(MediaIndex* /*index*/) {}

int DeviceList::rowCount(const QModelIndex& /*parent*/) const { return 0; }

QVariant DeviceList::data(const QModelIndex& /*index*/, int /*role*/) const {
  return {};
}

QString DeviceList::title() const { return {}; }

QUrl DeviceList::source(int /*row*/) const { return {}; }

QString DeviceList::name(int /*row*/) const { return {}; }

int DeviceList::indexOf(const QUrl& /*source*/) const { return -1; }

QList<QUrl> DeviceList::sources() const { return {}; }

int DeviceList::relocate(const QUrl& /*from*/, const QUrl& /*to*/) { return 0; }

void DeviceList::removeAt(const QUrl& /*url*/) {}

void DeviceList::indexChanged() {}

#include "moc_devicelist.cpp"  // IWYU pragma: keep

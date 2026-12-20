// SPDX-License-Identifier: BSD-3-Clause

#ifndef DEVICELIST_H
#define DEVICELIST_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>

#include "mediaentry.h"
#include "medialist.h"

namespace owl::library::database {

class MediaIndex;

/**
 * The device's videos and pictures, a list of the drawer of its own (the
 * user's request of 2026-11-16, "📱 Device"; the pictures since 2026-12-18):
 * what MediaIndex finds in the storage's media folders (Movies, Download,
 * DCIM, Pictures, Music), no songs, newest first, followed walk after walk.
 * Nothing of it is saved: the files are the list. It can't be sorted, cleared,
 * added to nor have entries removed: a + sends one to a playlist, as the
 * history's does.
 */
class DeviceList : public owl::library::MediaList {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("The device's videos and pictures: MediaLists makes it.")

 public:
  /** With the index main() made (MediaIndex::instance()), if any. */
  explicit DeviceList(QObject* parent = nullptr);

  /** The tests' own index. */
  void setIndex(MediaIndex* index);

  int rowCount(const QModelIndex& parent) const override;
  QVariant data(const QModelIndex& index, int role) const override;

  int count() const override { return static_cast<int>(entries_.size()); }
  QString title() const override;
  bool reorderable() const override { return false; }
  bool clearable() const override { return false; }
  bool addable() const override { return false; }
  bool removable() const override { return false; }
  QUrl source(int row) const override;
  QString name(int row) const override;
  int indexOf(const QUrl& source) const override;
  QList<QUrl> sources() const override;
  int relocate(const QUrl& from, const QUrl& to) override;
  void removeAt(const QUrl& url) override;
  void remove(int /*row*/) override {}
  void clear() override {}
  void move(int /*from*/, int /*to*/) override {}

 private:
  void indexChanged();

  QList<sources::Entry> entries_;
  QPointer<MediaIndex> index_;
  QMetaObject::Connection index_connection_;
};

}  // namespace owl::library::database

#endif  // DEVICELIST_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_STORAGE_VOLUMES_H
#define OWL_STORAGE_VOLUMES_H

#include <QList>
#include <QObject>
#include <QString>

/**
 * @file
 * The SD cards and USB drives (OTG) plugged in, which the file browser shows
 * as places (the user, 2026-12-22: "pede permissao de media externa", "e
 * otg"). ExternalVolumes.kt on Android; none elsewhere.
 */
namespace owl::storage::volumes {

/** A card or a drive that is mounted. */
struct Volume {
  QString name; /**< Android's: "SanDisk USB drive". */
  QString path; /**< /storage/<id>, or /mnt/media_rw/<id> for a USB drive. */

  friend bool operator==(const Volume&, const Volume&) = default;
};

/** ExternalVolumes.list()'s text: a path's line, then its name's. */
QList<Volume> parse(const QString& said);

/** What is plugged in now. It waits for Android: never on the GUI thread. */
QList<Volume> mounted();

/**
 * Whether this process has the group that opens a USB drive's folder. Android
 * gives it only to a process that starts with "All files access", never to
 * one already running when the user gives it. False off Android.
 */
bool processOpensDrives();

/** Says when a card or a drive may have come or gone. Of the GUI thread. */
class Watcher : public QObject {
  Q_OBJECT

 public:
  /** The one Watcher, which starts to listen at the first call. */
  static Watcher& instance();

 signals:
  void changed();

 private:
  Watcher();
};

}  // namespace owl::storage::volumes

#endif  // OWL_STORAGE_VOLUMES_H

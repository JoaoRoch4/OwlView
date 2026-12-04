// SPDX-License-Identifier: BSD-3-Clause

#ifndef FILEINFO_H
#define FILEINFO_H

#include <qqmlregistration.h>

#include "info.h"

namespace owl::storage {

/**
 * The file manager's info panel (an item's "Info"): the file or folder's
 * facts, read off the GUI thread (over FUSE a folder's count takes long).
 */
class FileInfo : public owl::presentation::ui::Info {
  Q_OBJECT
  QML_ELEMENT
  /** The length the playlist knows, if any (-1): a file's own isn't read. */
  Q_PROPERTY(qint64 durationMs READ durationMs WRITE setDurationMs NOTIFY
                 durationMsChanged FINAL)

 public:
  explicit FileInfo(QObject* parent = nullptr);
  ~FileInfo() override;

  qint64 durationMs() const { return duration_ms_; }
  void setDurationMs(qint64 duration_ms);

 signals:
  void durationMsChanged();

 protected:
  QList<owl::presentation::ui::InfoSection> gather(const QUrl& url) override;
  bool gathersOffThread() const override { return true; }

 private:
  qint64 duration_ms_ = -1;
};

}  // namespace owl::storage

#endif  // FILEINFO_H

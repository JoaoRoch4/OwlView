// SPDX-License-Identifier: BSD-3-Clause

#ifndef VIEWTOPS_H
#define VIEWTOPS_H

#include <QHash>
#include <QString>
#include <QUrl>
#include <functional>

#include "statefile.h"

namespace owl::storage {

/**
 * Where each folder's list stood: the item at its top when the user last
 * scrolled it, so the file browser opens a folder there again (going back up,
 * the drawer opening, the next run). view-tops.json through StateFile
 * (reflect-cpp), the most recent kMaxFolders folders.
 */
class ViewTops {
 public:
  static constexpr int kMaxFolders = 300;

  /** name: the file in the app's data folder (the tests give their own). */
  explicit ViewTops(const QString& name = QStringLiteral("view-tops.json"));

  /** The item kept for folder; empty for none. */
  QUrl top(const QUrl& folder) const;
  /** item is at the top of folder's list now; an empty one forgets it. */
  void keep(const QUrl& folder, const QUrl& item);
  /** Clock for the tests, in s since 1970. */
  void setClock(std::function<qint64()> now) { now_ = std::move(now); }

 private:
  struct Kept {
    QUrl item;
    qint64 at = 0; /**< When, for dropping the oldest. */
  };

  std::function<qint64()> now_;
  QHash<QString, Kept> tops_; /**< By the folder's URL, encoded. */
  owl::core::StateFile file_;
};

}  // namespace owl::storage

#endif  // VIEWTOPS_H

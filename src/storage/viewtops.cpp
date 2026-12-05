// SPDX-License-Identifier: BSD-3-Clause

#include "viewtops.h"

#include <QByteArray>
#include <QDateTime>
#include <algorithm>
#include <cstdint>
#include <map>
#include <rfl/json.hpp>
#include <string>
#include <utility>
#include <vector>

namespace owl::storage {

namespace {

/** view-tops.json (reflect-cpp), by folder; at in s since 1970. */
struct SavedTop {
  std::string item;
  int64_t at = 0;
};
using SavedTops = std::map<std::string, SavedTop>;

QString keyOf(const QUrl& folder) {
  return folder.toString(QUrl::FullyEncoded | QUrl::StripTrailingSlash);
}

}  // namespace

ViewTops::ViewTops(const QString& name)
    : now_([] { return QDateTime::currentSecsSinceEpoch(); }), file_(name) {
  if (file_.exists()) {
    const auto read = rfl::json::read<SavedTops, rfl::DefaultIfMissing>(
        file_.load().toStdString());
    if (read) {
      for (const auto& [folder, saved] : *read) {
        tops_.insert(QString::fromStdString(folder),
                     {QUrl(QString::fromStdString(saved.item)), saved.at});
      }
    } else {
      file_.setAside();
    }
  }
  // A copy on the GUI thread; the JSON is made on the writing thread.
  file_.setSnapshot([this] {
    SavedTops state;
    for (auto it = tops_.cbegin(); it != tops_.cend(); ++it) {
      state.emplace(
          it.key().toStdString(),
          SavedTop{it->item.toString(QUrl::FullyEncoded).toStdString(),
                   it->at});
    }
    return owl::core::StateFile::Serializer([state = std::move(state)] {
      return QByteArray::fromStdString(rfl::json::write(state));
    });
  });
}

QUrl ViewTops::top(const QUrl& folder) const {
  return tops_.value(keyOf(folder)).item;
}

void ViewTops::keep(const QUrl& folder, const QUrl& item) {
  const QString key = keyOf(folder);
  if (item.isEmpty()) {
    if (tops_.remove(key) > 0) file_.markDirty();
    return;
  }
  const auto found = tops_.constFind(key);
  if (found != tops_.cend() && found->item == item) return;
  tops_.insert(key, {item, now_()});
  if (tops_.size() > kMaxFolders) {
    // The folders scrolled longest ago go.
    std::vector<std::pair<qint64, QString>> ages;
    ages.reserve(static_cast<size_t>(tops_.size()));
    for (auto it = tops_.cbegin(); it != tops_.cend(); ++it) {
      ages.emplace_back(it->at, it.key());
    }
    std::ranges::sort(ages);
    const auto extra = static_cast<size_t>(tops_.size() - kMaxFolders);
    for (size_t i = 0; i < extra; ++i) tops_.remove(ages[i].second);
  }
  file_.markDirty();
}

}  // namespace owl::storage

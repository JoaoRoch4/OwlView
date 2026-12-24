// SPDX-License-Identifier: BSD-3-Clause

#include "selection.h"

namespace owl::storage {

void Selection::tell() {
  ++revision_;
  emit changed();
}

void Selection::toggle(const QUrl& source) {
  if (source.isEmpty()) return;
  if (ticked_.remove(source)) {
    order_.removeOne(source);
  } else {
    ticked_.insert(source);
    order_.append(source);
  }
  tell();
}

void Selection::add(const QList<QUrl>& sources) {
  const qsizetype before = order_.size();
  for (const QUrl& source : sources) {
    if (source.isEmpty() || ticked_.contains(source)) continue;
    ticked_.insert(source);
    order_.append(source);
  }
  if (order_.size() != before) tell();
}

void Selection::remove(const QUrl& source) {
  if (!ticked_.remove(source)) return;
  order_.removeOne(source);
  tell();
}

void Selection::move(const QUrl& from, const QUrl& to) {
  if (!ticked_.remove(from)) return;
  const qsizetype at = order_.indexOf(from);
  if (to.isEmpty() || ticked_.contains(to)) {
    order_.removeAt(at);
  } else {
    order_[at] = to;
    ticked_.insert(to);
  }
  tell();
}

void Selection::clear() {
  if (order_.isEmpty()) return;
  order_.clear();
  ticked_.clear();
  tell();
}

}  // namespace owl::storage

#include "moc_selection.cpp"  // IWYU pragma: keep

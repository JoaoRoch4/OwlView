// SPDX-License-Identifier: BSD-3-Clause

#include "masonrylayout.h"

#include <QVariant>
#include <algorithm>
#include <cmath>
#include <numeric>

#include "reorderable.h"

namespace owl::presentation::ui {

MasonryTile::MasonryTile(MasonryLayout* layout, int source_row)
    : QAbstractListModel(layout), layout_(layout), source_row_(source_row) {}

int MasonryTile::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : 1;
}

QVariant MasonryTile::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const QRectF rect = layout_->rectOf(source_row_);
  switch (role) {
    case kTileWidthRole:
      return qRound(rect.width());
    case kTileHeightRole:
      return qRound(rect.height());
    case kSourceRowRole:
      return source_row_;
    case kShowDurationRole:
      return rect.width() >= MasonryLayout::kDurationMinWidth;
    default: {
      QAbstractItemModel* model = layout_->model();
      return model ? model->data(model->index(source_row_, 0), role)
                   : QVariant();
    }
  }
}

QHash<int, QByteArray> MasonryTile::roleNames() const {
  QHash<int, QByteArray> names;
  if (layout_->model()) names = layout_->model()->roleNames();
  names.insert(kTileWidthRole, "tileWidth");
  names.insert(kTileHeightRole, "tileHeight");
  names.insert(kSourceRowRole, "sourceRow");
  names.insert(kShowDurationRole, "showDuration");
  return names;
}

void MasonryTile::changed(const QList<int>& roles) {
  emit dataChanged(index(0), index(0), roles);
}

MasonryLayout::MasonryLayout(QObject* parent) : QAbstractListModel(parent) {}

QRectF MasonryLayout::rectOf(int source_row) const {
  if (source_row < 0 || std::cmp_greater_equal(source_row, rects_.size())) {
    return {};
  }
  return rects_[static_cast<size_t>(source_row)];
}

void MasonryLayout::tilesChanged(const QList<int>& roles) {
  for (const auto& [row, tile] : tiles_) tile->changed(roles);
}

int MasonryLayout::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(visible_.size());
}

QVariant MasonryLayout::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const int row = visible_.at(static_cast<size_t>(index.row()));
  const QRectF& rect = rects_.at(static_cast<size_t>(row));
  switch (role) {
    case kTileXRole:
      return rect.x();
    case kTileYRole:
      return rect.y();
    case kTileWidthRole:
      return rect.width();
    case kTileHeightRole:
      return rect.height();
    case kSourceRowRole:
      return row;
    case kHeaderRole:
      return folderAt(row);
    case kTileRole: {
      auto& tile = tiles_[row];
      // Made when a delegate first asks; gone when the row leaves.
      if (tile == nullptr) {
        tile = new MasonryTile(const_cast<MasonryLayout*>(this), row);
      }
      return QVariant::fromValue(static_cast<QObject*>(tile));
    }
    default:
      // The list's own roles, passed on.
      return model_ ? model_->data(model_->index(row, 0), role) : QVariant();
  }
}

QHash<int, QByteArray> MasonryLayout::roleNames() const {
  QHash<int, QByteArray> names;
  if (model_) names = model_->roleNames();
  names.insert(kTileXRole, "tileX");
  names.insert(kTileYRole, "tileY");
  names.insert(kTileWidthRole, "tileWidth");
  names.insert(kTileHeightRole, "tileHeight");
  names.insert(kSourceRowRole, "sourceRow");
  names.insert(kHeaderRole, "header");
  names.insert(kTileRole, "tile");
  return names;
}

int MasonryLayout::columnsFor(qreal width, qreal min_width, qreal gap) {
  if (width <= 0 || min_width <= 0) return 1;
  return std::max(
      1, static_cast<int>(std::floor((width + gap) / (min_width + gap))));
}

QSizeF MasonryLayout::tileSize(qreal column_width, double aspect,
                               qreal fit_height) {
  if (aspect <= 0) aspect = kDefaultAspect;
  const qreal height = column_width / aspect;
  if (fit_height > 0 && height > fit_height) {
    // Taller than the list shows: as tall as it, narrower, at its shape.
    return {fit_height * aspect, fit_height};
  }
  return {column_width, height};
}

qreal MasonryLayout::postStart(qreal y, int direction) const {
  // One pixel of slack: the view stops a hair off a tile's top.
  qreal best = -1;
  for (const QRectF& rect : rects_) {
    const qreal top = rect.top();
    if (direction > 0 ? top > y + 1 && (best < 0 || top < best)
                      : top < y - 1 && top > best) {
      best = top;
    }
  }
  return best;
}

int MasonryLayout::sourceRowAt(qreal y) const {
  for (size_t row = 0; row < rects_.size(); ++row) {
    if (rects_[row].bottom() > y) return static_cast<int>(row);
  }
  return -1;
}

qreal MasonryLayout::yOf(int source_row) const {
  if (source_row < 0 || std::cmp_greater_equal(source_row, rects_.size())) {
    return -1;
  }
  return rects_[static_cast<size_t>(source_row)].top();
}

void MasonryLayout::setModel(QAbstractItemModel* model) {
  if (model == model_) return;
  for (const QMetaObject::Connection& connection :
       std::as_const(connections_)) {
    disconnect(connection);
  }
  connections_.clear();
  if (dragged_ >= 0) {
    dragged_ = -1;
    emit dragChanged();
  }
  // The rows held name the old list's items: gone before the new one's.
  beginResetModel();
  visible_.clear();
  rects_.clear();
  for (const auto& [row, tile] : tiles_) tile->deleteLater();
  tiles_.clear();
  model_ = model;
  endResetModel();
  source_roles_.clear();
  can_reorder_ = {};
  move_ = {};
  if (model_) {
    const QHash<int, QByteArray> names = model_->roleNames();
    for (auto it = names.cbegin(); it != names.cend(); ++it) {
      source_roles_.insert(it.value(), it.key());
    }
    // The list's order, if the user keeps one: only through the delegates.
    if (auto* reorderable = qobject_cast<owl::library::Reorderable*>(model_)) {
      can_reorder_ =
          owl::HDelegate<bool()>::bind<&owl::library::Reorderable::canReorder>(
              *reorderable);
      move_ =
          owl::HDelegate<void(int, int)>::bind<&owl::library::Reorderable::move>(
              *reorderable);
    }
    const auto reshaped = [this] { sourceReshaped(); };
    connections_ = {
        connect(model_, &QAbstractItemModel::rowsInserted, this,
                [this](const QModelIndex&, int first, int) {
                  // A page more at the end: placed after the others,
                  // nothing moves. Anywhere else, everything may.
                  if (dragged_ < 0 && std::cmp_equal(first, order_.size())) {
                    if (!active_) return;
                    const int count = model_->rowCount();
                    for (int row = first; row < count; ++row) {
                      order_.push_back(row);
                    }
                    place(first);
                    updateVisible();
                  } else {
                    sourceReshaped();
                  }
                }),
        connect(model_, &QAbstractItemModel::rowsRemoved, this, reshaped),
        connect(model_, &QAbstractItemModel::rowsMoved, this, reshaped),
        connect(model_, &QAbstractItemModel::modelReset, this, reshaped),
        connect(model_, &QAbstractItemModel::layoutChanged, this, reshaped),
        connect(model_, &QAbstractItemModel::dataChanged, this,
                [this](const QModelIndex& top_left,
                       const QModelIndex& bottom_right,
                       const QList<int>& roles) {
                  // A shape learnt moves every tile after it; anything else
                  // only the tiles showing it.
                  const int first = top_left.row();
                  const int last = bottom_right.row();
                  const qreal column_width = columnWidth();
                  for (int row = first; row <= last; ++row) {
                    if (std::cmp_greater_equal(row, rects_.size())) break;
                    const QRectF& rect = rects_[static_cast<size_t>(row)];
                    if (folderAt(row)) continue;
                    const QSizeF size =
                        tileSize(column_width, aspectAt(row), fit_height_);
                    if (std::abs(size.height() - rect.height()) > 0.5 ||
                        std::abs(size.width() - rect.width()) > 0.5) {
                      relayout();
                      break;
                    }
                  }
                  for (size_t at = 0; at < visible_.size(); ++at) {
                    if (visible_[at] >= first && visible_[at] <= last) {
                      const QModelIndex changed = index(static_cast<int>(at));
                      emit dataChanged(changed, changed, roles);
                      const auto tile = tiles_.find(visible_[at]);
                      if (tile != tiles_.end()) tile->second->changed(roles);
                    }
                  }
                }),
    };
  }
  emit modelChanged();
  relayout();
}

void MasonryLayout::setWidth(qreal width) {
  if (qFuzzyCompare(width, width_)) return;
  width_ = width;
  relayout();
}

void MasonryLayout::setMinColumnWidth(qreal width) {
  if (qFuzzyCompare(width, min_column_width_)) return;
  min_column_width_ = width;
  relayout();
}

void MasonryLayout::setGap(qreal gap) {
  if (qFuzzyCompare(gap + 1, gap_ + 1)) return;
  gap_ = gap;
  relayout();
}

void MasonryLayout::setFixedColumns(int count) {
  count = std::max(0, count);
  if (count == fixed_columns_) return;
  fixed_columns_ = count;
  relayout();
}

void MasonryLayout::setFitHeight(qreal height) {
  height = std::max<qreal>(0, height);
  if (qFuzzyCompare(height + 1, fit_height_ + 1)) return;
  fit_height_ = height;
  relayout();
}

void MasonryLayout::setHeaderHeight(qreal height) {
  if (qFuzzyCompare(height + 1, header_height_ + 1)) return;
  header_height_ = height;
  relayout();
}

void MasonryLayout::setIndent(qreal indent) {
  if (qFuzzyCompare(indent + 1, indent_ + 1)) return;
  indent_ = indent;
  relayout();
}

void MasonryLayout::setViewportY(qreal y) {
  if (qFuzzyCompare(y, viewport_y_)) return;
  viewport_y_ = y;
  emit viewportChanged();
  updateVisible();
}

void MasonryLayout::setViewportHeight(qreal height) {
  if (qFuzzyCompare(height, viewport_height_)) return;
  viewport_height_ = height;
  emit viewportChanged();
  updateVisible();
}

void MasonryLayout::setActive(bool active) {
  if (active == active_) return;
  active_ = active;
  if (!active_ && dragged_ >= 0) finishDrag(false);
  emit activeChanged();
  relayout();
}

bool MasonryLayout::canReorder() const {
  return active_ && can_reorder_ && can_reorder_();
}

bool MasonryLayout::beginDrag(int source_row) {
  if (!canReorder() || dragged_ >= 0 || source_row < 0 ||
      std::cmp_greater_equal(source_row, order_.size()) ||
      folderAt(source_row)) {
    return false;
  }
  dragged_ = source_row;
  emit dragChanged();
  return true;
}

void MasonryLayout::dragTo(qreal x, qreal y) {
  if (dragged_ < 0) return;
  // Still over its own place: nothing moves.
  if (rects_[static_cast<size_t>(dragged_)].contains(x, y)) return;
  // The tile under the finger; off every tile, the nearest one above it
  // (the lowest top over y), the one closest across among equals.
  int target = -1;
  qreal best_top = -1;
  qreal best_across = 0;
  for (size_t row = 0; row < rects_.size(); ++row) {
    if (std::cmp_equal(row, dragged_)) continue;
    const QRectF& rect = rects_[row];
    if (rect.contains(x, y)) {
      target = static_cast<int>(row);
      break;
    }
    if (rect.top() > y) continue;
    const qreal across = std::abs(rect.center().x() - x);
    if (rect.top() > best_top || (rect.top() == best_top && across < best_across)) {
      best_top = rect.top();
      best_across = across;
      target = static_cast<int>(row);
    }
  }
  if (target < 0) return;
  const auto from = std::ranges::find(order_, dragged_);
  const auto to = std::ranges::find(order_, target);
  if (from == order_.end() || to == order_.end() || from == to) return;
  // The dragged item takes the target's place; those between shift by one.
  if (from < to) {
    std::rotate(from, from + 1, to + 1);
  } else {
    std::rotate(to, from, from + 1);
  }
  relayout();
}

void MasonryLayout::endDrag() { finishDrag(true); }

void MasonryLayout::cancelDrag() { finishDrag(false); }

void MasonryLayout::finishDrag(bool move) {
  if (dragged_ < 0) return;
  const int from = dragged_;
  const auto place = std::ranges::find(order_, from);
  const int to = place == order_.end()
                     ? from
                     : static_cast<int>(place - order_.begin());
  dragged_ = -1;
  emit dragChanged();
  resetOrder();
  // The list moves it (and says so: laid out again then); laid out here too
  // in case it didn't.
  if (move && from != to && move_) move_(from, to);
  relayout();
}

QVariant MasonryLayout::sourceValue(int row, const QByteArray& name,
                                    const QVariant& fallback) const {
  const auto role = source_roles_.constFind(name);
  if (!model_ || role == source_roles_.cend()) return fallback;
  const QVariant value = model_->data(model_->index(row, 0), *role);
  return value.isValid() ? value : fallback;
}

double MasonryLayout::aspectAt(int row) const {
  const double aspect = sourceValue(row, "aspect", kDefaultAspect).toDouble();
  return aspect > 0 ? aspect : kDefaultAspect;
}

bool MasonryLayout::folderAt(int row) const {
  return sourceValue(row, "isFolder", false).toBool();
}

int MasonryLayout::depthAt(int row) const {
  return sourceValue(row, "depth", 0).toInt();
}

void MasonryLayout::resetOrder() {
  order_.resize(model_ ? static_cast<size_t>(model_->rowCount()) : 0);
  std::iota(order_.begin(), order_.end(), 0);
}

void MasonryLayout::sourceReshaped() {
  // The rows a drag was moving among are gone or elsewhere: it ends.
  if (dragged_ >= 0) {
    dragged_ = -1;
    emit dragChanged();
  }
  resetOrder();
  relayout();
}

qreal MasonryLayout::columnWidth() const {
  return (width_ - gap_ * (columns_ - 1)) / columns_;
}

void MasonryLayout::relayout() {
  columns_ = fixed_columns_ > 0 ? fixed_columns_
                                : columnsFor(width_, min_column_width_, gap_);
  const size_t count =
      active_ && model_ ? static_cast<size_t>(model_->rowCount()) : 0;
  if (dragged_ < 0 || order_.size() != count) {
    if (dragged_ >= 0) {
      dragged_ = -1;
      emit dragChanged();
    }
    resetOrder();
    if (!active_) order_.clear();
  }
  rects_.assign(count, QRectF());
  bottoms_.assign(static_cast<size_t>(columns_), 0);
  content_height_ = 0;
  place(0);
  placesChanged();
  updateVisible();
}

void MasonryLayout::place(int first) {
  const auto count = static_cast<int>(order_.size());
  if (!active_ || width_ <= 0 || count <= first) {
    emit layoutChanged();
    return;
  }
  const qreal column_width = columnWidth();
  rects_.resize(static_cast<size_t>(count));
  for (int at = first; at < count; ++at) {
    const int row = order_[static_cast<size_t>(at)];
    if (folderAt(row)) {
      // A band across, under the tallest column; the columns start again
      // under it.
      const qreal top = *std::ranges::max_element(bottoms_);
      const qreal x = depthAt(row) * indent_;
      rects_[static_cast<size_t>(row)] =
          QRectF(x, top, width_ - x, header_height_);
      std::ranges::fill(bottoms_, top + header_height_ + gap_);
      continue;
    }
    const QSizeF size = tileSize(column_width, aspectAt(row), fit_height_);
    // The shortest column, the leftmost of equals.
    const auto shortest = std::ranges::min_element(bottoms_);
    const auto column = static_cast<int>(shortest - bottoms_.begin());
    const qreal y = *shortest;
    // A narrowed picture (fitHeight) in the middle of its column.
    const qreal x =
        column * (column_width + gap_) + (column_width - size.width()) / 2;
    rects_[static_cast<size_t>(row)] = QRectF(QPointF(x, y), size);
    *shortest = y + size.height() + gap_;
  }
  content_height_ =
      std::max<qreal>(0, *std::ranges::max_element(bottoms_) - gap_);
  emit layoutChanged();
}

void MasonryLayout::placesChanged() {
  if (visible_.empty()) return;
  // Rows whose entry left the list go in updateVisible(); the rest moved,
  // or show another item of the list (a row removed before them).
  int last = -1;
  for (size_t at = 0; at < visible_.size(); ++at) {
    if (static_cast<size_t>(visible_[at]) < rects_.size()) {
      last = static_cast<int>(at);
    }
  }
  if (last >= 0) emit dataChanged(index(0), index(last));
  tilesChanged({});
}

void MasonryLayout::updateVisible() {
  std::vector<int> next;
  if (viewport_height_ > 0) {
    // A screen above and one below, made before they show.
    const qreal top = viewport_y_ - viewport_height_;
    const qreal bottom = viewport_y_ + 2 * viewport_height_;
    for (size_t row = 0; row < rects_.size(); ++row) {
      if (rects_[row].bottom() >= top && rects_[row].top() <= bottom) {
        next.push_back(static_cast<int>(row));
      }
    }
  }
  const auto kept = [&next](int row) {
    return std::ranges::binary_search(next, row);
  };
  // The tiles of rows no longer held, gone (QML may hold one a moment).
  for (auto tile = tiles_.begin(); tile != tiles_.end();) {
    if (kept(tile->first)) {
      ++tile;
    } else {
      tile->second->deleteLater();
      tile = tiles_.erase(tile);
    }
  }
  // Out: runs of rows no longer near, from the end.
  for (int at = static_cast<int>(visible_.size()) - 1; at >= 0;) {
    if (kept(visible_[static_cast<size_t>(at)])) {
      --at;
      continue;
    }
    int from = at;
    while (from > 0 && !kept(visible_[static_cast<size_t>(from - 1)])) --from;
    beginRemoveRows({}, from, at);
    visible_.erase(visible_.begin() + from, visible_.begin() + at + 1);
    endRemoveRows();
    at = from - 1;
  }
  // In: what is left is in next, in order; runs of new rows go between.
  for (size_t at = 0; at < next.size();) {
    if (at < visible_.size() && visible_[at] == next[at]) {
      ++at;
      continue;
    }
    size_t end = at;
    while (end < next.size() &&
           (at >= visible_.size() || next[end] < visible_[at])) {
      ++end;
    }
    beginInsertRows({}, static_cast<int>(at), static_cast<int>(end) - 1);
    visible_.insert(visible_.begin() + static_cast<std::ptrdiff_t>(at),
                    next.begin() + static_cast<std::ptrdiff_t>(at),
                    next.begin() + static_cast<std::ptrdiff_t>(end));
    endInsertRows();
    at = end;
  }
}

}  // namespace owl::presentation::ui

#include "moc_masonrylayout.cpp"  // IWYU pragma: keep

// SPDX-License-Identifier: BSD-3-Clause

#include "masonrylayout.h"

#include <QVariant>
#include <algorithm>
#include <cmath>

namespace owl::presentation::ui {

namespace {

/**
 * In Masonry, a very tall picture (a comic strip) keeps a tile this many
 * columns tall at most, cropped: whole, one strip would fill screens. One
 * column and Two columns show it whole, no taller than fitHeight.
 */
constexpr qreal kMaxTallness = 3;

}  // namespace

MasonryLayout::MasonryLayout(QObject* parent) : QAbstractListModel(parent) {}

int MasonryLayout::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(visible_.size());
}

QVariant MasonryLayout::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const int row = visible_.at(static_cast<size_t>(index.row()));
  const QRectF& rect = rects_.at(static_cast<size_t>(row));
  switch (role) {
    case kItemRole:
      return QVariant::fromValue(itemAt(row));
    case kTileXRole:
      return rect.x();
    case kTileYRole:
      return rect.y();
    case kTileWidthRole:
      return rect.width();
    case kTileHeightRole:
      return rect.height();
    default:
      return {};
  }
}

QHash<int, QByteArray> MasonryLayout::roleNames() const {
  return {{kItemRole, "item"},
          {kTileXRole, "tileX"},
          {kTileYRole, "tileY"},
          {kTileWidthRole, "tileWidth"},
          {kTileHeightRole, "tileHeight"}};
}

int MasonryLayout::columnsFor(qreal width, qreal min_width, qreal gap) {
  if (width <= 0 || min_width <= 0) return 1;
  return std::max(
      1, static_cast<int>(std::floor((width + gap) / (min_width + gap))));
}

QSizeF MasonryLayout::tileSize(qreal column_width, double aspect, bool whole,
                               qreal fit_height) {
  if (aspect <= 0) aspect = kDefaultAspect;
  const qreal height = column_width / aspect;
  if (!whole) {
    // Masonry: a strip is cropped, whole it would fill screens.
    return {column_width, std::min(height, column_width * kMaxTallness)};
  }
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

void MasonryLayout::setStream(owl::library::home::HomeStream* stream) {
  if (stream == stream_) return;
  for (const QMetaObject::Connection& connection :
       std::as_const(connections_)) {
    disconnect(connection);
  }
  connections_.clear();
  stream_ = stream;
  if (stream_) {
    connections_ = {
        // A page more: placed after the others, nothing moves.
        connect(stream_, &QAbstractItemModel::rowsInserted, this,
                [this](const QModelIndex&, int first, int) {
                  place(first);
                  updateVisible();
                }),
        connect(stream_, &QAbstractItemModel::modelReset, this,
                &MasonryLayout::relayout),
        connect(stream_, &QAbstractItemModel::dataChanged, this,
                [this](const QModelIndex& top_left,
                       const QModelIndex& bottom_right) {
                  // A shape learnt moves every tile after it; anything else
                  // only the tiles showing it.
                  const int first = top_left.row();
                  const int last = bottom_right.row();
                  const qreal column_width = columnWidth();
                  for (int row = first; row <= last; ++row) {
                    if (static_cast<size_t>(row) >= rects_.size()) break;
                    const QSizeF size =
                        tileSize(column_width, itemAt(row).aspect,
                                 fixed_columns_ > 0, fit_height_);
                    if (std::abs(size.height() - rects_[row].height()) > 0.5 ||
                        std::abs(size.width() - rects_[row].width()) > 0.5) {
                      relayout();
                      return;
                    }
                  }
                  for (size_t at = 0; at < visible_.size(); ++at) {
                    if (visible_[at] >= first && visible_[at] <= last) {
                      const QModelIndex changed = index(static_cast<int>(at));
                      emit dataChanged(changed, changed, {kItemRole});
                    }
                  }
                }),
    };
  }
  emit streamChanged();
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
  if (qFuzzyCompare(gap, gap_)) return;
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

owl::library::home::HomeItem MasonryLayout::itemAt(int source_row) const {
  if (!stream_) return {};
  return stream_
      ->data(stream_->index(source_row),
             owl::library::home::HomeStream::kItemRole)
      .value<owl::library::home::HomeItem>();
}

qreal MasonryLayout::columnWidth() const {
  return (width_ - gap_ * (columns_ - 1)) / columns_;
}

void MasonryLayout::relayout() {
  columns_ = fixed_columns_ > 0 ? fixed_columns_
                                : columnsFor(width_, min_column_width_, gap_);
  rects_.clear();
  bottoms_.assign(static_cast<size_t>(columns_), 0);
  content_height_ = 0;
  place(0);
  placesChanged();
  updateVisible();
}

void MasonryLayout::place(int first) {
  const int count = stream_ ? stream_->rowCount({}) : 0;
  if (width_ <= 0 || count <= first) {
    emit layoutChanged();
    return;
  }
  const qreal column_width = columnWidth();
  rects_.resize(static_cast<size_t>(first));
  for (int row = first; row < count; ++row) {
    const QSizeF size = tileSize(column_width, itemAt(row).aspect,
                                 fixed_columns_ > 0, fit_height_);
    // The shortest column, the leftmost of equals.
    const auto shortest = std::ranges::min_element(bottoms_);
    const auto column = static_cast<int>(shortest - bottoms_.begin());
    const qreal y = *shortest;
    // A narrowed picture (fitHeight) in the middle of its column.
    const qreal x =
        column * (column_width + gap_) + (column_width - size.width()) / 2;
    rects_.emplace_back(QPointF(x, y), size);
    *shortest = y + size.height() + gap_;
  }
  content_height_ =
      std::max<qreal>(0, *std::ranges::max_element(bottoms_) - gap_);
  emit layoutChanged();
}

void MasonryLayout::placesChanged() {
  if (visible_.empty()) return;
  // Rows whose entry left the stream go in updateVisible(); the rest moved.
  int last = -1;
  for (size_t at = 0; at < visible_.size(); ++at) {
    if (static_cast<size_t>(visible_[at]) < rects_.size()) {
      last = static_cast<int>(at);
    }
  }
  if (last >= 0) emit dataChanged(index(0), index(last));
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

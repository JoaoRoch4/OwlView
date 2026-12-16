// SPDX-License-Identifier: BSD-3-Clause

#include "tilelayout.h"

#include <QtMath>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <utility>

#include "justify.h"
#include "settingswriter.h"
#include "tileviewmodes.h"

namespace owl::presentation::ui {

namespace {

/** Double's justified rows are this much of rowHeight. */
constexpr double kDoubleScale = 0.62;
/** No view shows more pictures side by side, Square aside. */
constexpr int kMaxPerRow = 2;
/** Square's smallest side: as many squares as fit at this or more. */
constexpr double kSquareMinSide = 110;

/**
 * A mode kept by QSettings, of this version or the one before (Small, 2,
 * became Double).
 */
TileLayout::ViewMode modeOf(int saved) {
  switch (saved) {
    case 1:
    case 2:
      return TileLayout::Double;
    case 3:
      return TileLayout::List;
    case 6:
      return TileLayout::Square;
    default:
      return TileLayout::Masonry;
  }
}
/** A frame narrower than this has no room for its duration chip. */
constexpr int kDurationMinWidth = 150;
constexpr double kDefaultAspect = 16.0 / 9.0;
/** Thumbnails come one by one: their shapes are laid out together. */
constexpr int kLayoutDelayMs = 150;
constexpr int kClean = std::numeric_limits<int>::max();

}  // namespace

TileLayout::TileLayout(QObject* parent) : QAbstractListModel(parent) {
  views_ = new TileViewModes(this);
  settings_.beginGroup("views");
  layout_timer_.setSingleShot(true);
  layout_timer_.setInterval(kLayoutDelayMs);
  connect(&layout_timer_, &QTimer::timeout, this, &TileLayout::relayout);
}

TileLayout::~TileLayout() = default;

int TileLayout::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant TileLayout::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() >= rows_.size()) return {};
  const Spec& spec = specs_[index.row()];
  switch (role) {
    case kKindRole:
      return spec.kind;
    case kRowHeightRole:
      return spec.height;
    case kIndentRole:
      return spec.indent;
    case kFirstRole:
      return spec.first;
    case kTilesRole:
      return QVariant::fromValue(static_cast<QObject*>(rows_[index.row()]));
    default:
      return {};
  }
}

QHash<int, QByteArray> TileLayout::roleNames() const {
  return {{kKindRole, "kind"},
          {kRowHeightRole, "rowHeight"},
          {kIndentRole, "indent"},
          {kFirstRole, "first"},
          {kTilesRole, "tiles"}};
}

void TileLayout::setModel(QAbstractItemModel* model) {
  if (model == model_) return;
  for (const QMetaObject::Connection& connection :
       std::as_const(connections_)) {
    disconnect(connection);
  }
  connections_.clear();
  beginResetModel();
  clearRows();
  model_ = model;
  source_roles_.clear();
  if (model_) {
    const QHash<int, QByteArray> names = model_->roleNames();
    for (auto it = names.cbegin(); it != names.cend(); ++it) {
      source_roles_.insert(it.value(), it.key());
    }
    const auto from_first = [this](const QModelIndex&, int first) {
      sourceMoved(first);
    };
    const auto all = [this] { sourceMoved(0); };
    connections_ = {
        connect(model_, &QAbstractItemModel::rowsInserted, this, from_first),
        connect(model_, &QAbstractItemModel::rowsRemoved, this, from_first),
        connect(model_, &QAbstractItemModel::rowsMoved, this,
                [this](const QModelIndex&, int first, int, const QModelIndex&,
                       int to) { sourceMoved(std::min(first, to)); }),
        connect(model_, &QAbstractItemModel::modelReset, this, all),
        connect(model_, &QAbstractItemModel::layoutChanged, this, all),
        connect(model_, &QAbstractItemModel::dataChanged, this,
                &TileLayout::sourceDataChanged),
    };
  }
  endResetModel();
  emit modelChanged();
  scheduleLayout();
}

void TileLayout::setWidth(qreal width) {
  if (qFuzzyCompare(width, width_)) return;
  width_ = width;
  emit layoutChanged();
  layout_timer_.start(0);
}

void TileLayout::setRowHeight(qreal height) {
  if (qFuzzyCompare(height, row_height_)) return;
  row_height_ = height;
  emit layoutChanged();
  layout_timer_.start(0);
}

void TileLayout::setGap(qreal gap) {
  if (qFuzzyCompare(gap + 1, gap_ + 1)) return;
  gap_ = gap;
  emit layoutChanged();
  layout_timer_.start(0);
}

void TileLayout::setFeed(bool feed) {
  if (feed == feed_) return;
  feed_ = feed;
  emit layoutChanged();
  layout_timer_.start(0);
}

void TileLayout::setFeedMaxHeight(qreal height) {
  if (qFuzzyCompare(height, feed_max_height_)) return;
  feed_max_height_ = height;
  emit layoutChanged();
  layout_timer_.start(0);
}

void TileLayout::setIndent(qreal indent) {
  if (qFuzzyCompare(indent + 1, indent_ + 1)) return;
  indent_ = indent;
  emit layoutChanged();
  layout_timer_.start(0);
}

void TileLayout::setMode(ViewMode mode) {
  if (mode == Single || mode == Two) mode = Double;  // The home screen's.
  if (mode == mode_) return;
  mode_ = mode;
  if (!settings_key_.isEmpty()) {
    // On the settings writer, not here: QSettings would sync on this (the
    // GUI) thread.
    owl::core::SettingsWriter::write(QStringLiteral("views/") + settings_key_,
                                     static_cast<int>(mode_));
  }
  emit modeChanged();
  layout_timer_.start(0);
}

void TileLayout::setColumns(int columns) {
  columns = std::max(0, columns);
  if (columns == columns_) return;
  columns_ = columns;
  if (!settings_key_.isEmpty()) {
    owl::core::SettingsWriter::write(
        QStringLiteral("views/") + settings_key_ + QStringLiteral("Columns"),
        columns_);
  }
  emit columnsChanged();
}

void TileLayout::setSettingsKey(const QString& key) {
  if (key == settings_key_) return;
  settings_key_ = key;
  if (!settings_key_.isEmpty()) {
    const int saved =
        settings_.value(settings_key_, static_cast<int>(mode_)).toInt();
    mode_ = modeOf(saved);
    const int columns =
        std::max(0, settings_.value(settings_key_ + QStringLiteral("Columns"),
                                    columns_)
                        .toInt());
    if (columns != columns_) {
      columns_ = columns;
      emit columnsChanged();
    }
    layout_timer_.start(0);
  }
  emit modeChanged();
}

void TileLayout::setActive(bool active) {
  if (active == active_) return;
  active_ = active;
  if (!active_) {
    layout_timer_.stop();
    beginResetModel();
    clearRows();
    endResetModel();
  } else {
    layout_timer_.start(0);
  }
  emit activeChanged();
}

ViewModes* TileLayout::views() const { return views_; }

void TileLayout::nextMode() { views_->next(); }

int TileLayout::rowOf(int source_row) const {
  const auto after = std::upper_bound(
      specs_.cbegin(), specs_.cend(), source_row,
      [](int row, const Spec& spec) { return row < spec.first; });
  if (after == specs_.cbegin()) return -1;
  const auto spec = after - 1;
  return source_row < spec->first + static_cast<int>(spec->widths.size())
             ? static_cast<int>(spec - specs_.cbegin())
             : -1;
}

int TileLayout::firstOf(int row) const {
  return row >= 0 && std::cmp_less(row, specs_.size())
             ? specs_[static_cast<size_t>(row)].first
             : -1;
}

void TileLayout::scheduleLayout() {
  // The first layout, or a new mode or width: at once, not after the delay.
  if (specs_.empty()) {
    layout_timer_.start(0);
  } else if (!layout_timer_.isActive()) {
    layout_timer_.start(kLayoutDelayMs);
  }
}

void TileLayout::sourceMoved(int row) {
  // At once, not after the delay: until then the rows would read the
  // source's items at their old places (a removed one past its end).
  dirty_from_ = std::min(dirty_from_, row);
  layout_timer_.stop();
  relayout();
}

QVariant TileLayout::sourceValue(int row, const QByteArray& name,
                                 const QVariant& fallback) const {
  const auto role = source_roles_.constFind(name);
  if (role == source_roles_.cend()) return fallback;
  return model_->data(model_->index(row, 0), *role);
}

std::vector<TileLayout::Spec> TileLayout::specs() const {
  std::vector<Spec> specs;
  if (!model_ || width_ <= 0) return specs;
  const int count = model_->rowCount();
  const double row_height =
      row_height_ * (mode_ == Double ? kDoubleScale : 1.0);
  const auto folder = [this](int row) {
    return sourceValue(row, "isFolder", false).toBool();
  };
  const auto depth = [this](int row) {
    return sourceValue(row, "depth", 0).toInt();
  };
  const auto aspect = [this](int row) {
    const double value = sourceValue(row, "aspect", kDefaultAspect).toDouble();
    return value > 0 ? value : kDefaultAspect;
  };

  int row = 0;
  while (row < count) {
    const int level = depth(row);
    const int indent = qRound(level * indent_);
    if (folder(row) || mode_ == List) {
      Spec spec;
      spec.kind = folder(row) ? Header : Line;
      spec.first = row;
      spec.indent = indent;
      spec.widths = {qRound(width_) - indent};
      specs.push_back(std::move(spec));
      ++row;
      continue;
    }
    // A run of files at one level, laid out together, across the whole
    // width at any depth (the user's request of 2026-11-16: in an open
    // folder the frames shrank by its indent); the headers above them show
    // the tree.
    int end = row;
    while (end < count && !folder(end) && depth(end) == level) ++end;
    const double width = width_;
    if (mode_ == Square) {
      // Equal squares, as many across as fit at kSquareMinSide or more.
      const int across = std::max(
          1, static_cast<int>((width + gap_) / (kSquareMinSide + gap_)));
      const int side = static_cast<int>((width - gap_ * (across - 1)) / across);
      for (int first = row; first < end; first += across) {
        Spec spec;
        spec.first = first;
        spec.height = side;
        spec.widths.assign(static_cast<std::size_t>(std::min(across, end - first)),
                           side);
        specs.push_back(std::move(spec));
      }
    } else if (feed_ && mode_ == Masonry) {
      for (int item = row; item < end; ++item) {
        Spec spec;
        spec.first = item;
        spec.height = qRound(std::min(width / aspect(item), feed_max_height_));
        spec.widths = {static_cast<int>(width)};
        spec.feed = true;
        specs.push_back(std::move(spec));
      }
    } else {
      std::vector<double> aspects;
      aspects.reserve(end - row);
      for (int item = row; item < end; ++item) aspects.push_back(aspect(item));
      for (JustifiedRow& justified :
           justify(aspects, width, row_height, gap_, kMaxPerRow)) {
        Spec spec;
        spec.first = row + justified.first;
        spec.height = justified.height;
        spec.widths = std::move(justified.widths);
        specs.push_back(std::move(spec));
      }
    }
    row = end;
  }
  return specs;
}

void TileLayout::relayout() {
  if (!active_) return;  // Laid out when the drawer opens.
  std::vector<Spec> next = specs();
  const int dirty_from = std::exchange(dirty_from_, kClean);
  // The rows alike before the first change stay, with their delegates; so do
  // those alike at the end when no item moved (only shapes changed).
  const auto clean = [dirty_from](const Spec& spec) {
    return spec.first + static_cast<int>(spec.widths.size()) <= dirty_from;
  };
  std::size_t head = 0;
  while (head < specs_.size() && head < next.size() &&
         specs_[head] == next[head] && clean(specs_[head])) {
    ++head;
  }
  std::size_t tail = 0;
  if (dirty_from == kClean) {
    while (tail < specs_.size() - head && tail < next.size() - head &&
           specs_[specs_.size() - 1 - tail] == next[next.size() - 1 - tail]) {
      ++tail;
    }
  }
  const std::size_t old_end = specs_.size() - tail;
  const std::size_t new_end = next.size() - tail;
  if (head == old_end && head == new_end) return;
  if (head < old_end) {
    beginRemoveRows(QModelIndex(), static_cast<int>(head),
                    static_cast<int>(old_end) - 1);
    for (std::size_t row = head; row < old_end; ++row) {
      rows_[static_cast<qsizetype>(row)]
          ->deleteLater();  // QML may hold it a while.
    }
    rows_.remove(static_cast<qsizetype>(head),
                 static_cast<qsizetype>(old_end - head));
    specs_.erase(specs_.begin() + static_cast<std::ptrdiff_t>(head),
                 specs_.begin() + static_cast<std::ptrdiff_t>(old_end));
    endRemoveRows();
  }
  if (head < new_end) {
    beginInsertRows(QModelIndex(), static_cast<int>(head),
                    static_cast<int>(new_end) - 1);
    for (std::size_t row = head; row < new_end; ++row) {
      rows_.insert(static_cast<qsizetype>(row),
                   new TileRow(model_, next[row], this));
      specs_.insert(specs_.begin() + static_cast<std::ptrdiff_t>(row),
                    std::move(next[row]));
    }
    endInsertRows();
  }
  emit laidOut();
}

void TileLayout::sourceDataChanged(const QModelIndex& top_left,
                                   const QModelIndex& bottom_right,
                                   const QList<int>& roles) {
  const int first = top_left.row();
  const int last = bottom_right.row();
  // A frame's shape, or what makes a header, may have changed.
  const QList<int> layout_roles{source_roles_.value("aspect", -1),
                                source_roles_.value("isFolder", -1),
                                source_roles_.value("depth", -1)};
  if (roles.isEmpty() ||
      std::any_of(roles.cbegin(), roles.cend(),
                  [&](int role) { return layout_roles.contains(role); })) {
    scheduleLayout();
  }
  // The rows holding those items (sorted by first): they pass it on.
  auto row = std::upper_bound(rows_.cbegin(), rows_.cend(), first,
                              [](int source_row, const TileRow* tiles) {
                                return source_row < tiles->first();
                              });
  if (row != rows_.cbegin()) --row;
  for (; row != rows_.cend() && (*row)->first() <= last; ++row) {
    (*row)->sourceChanged(first, last, roles);
  }
}

void TileLayout::clearRows() {
  for (TileRow* row : std::as_const(rows_)) row->deleteLater();
  rows_.clear();
  specs_.clear();
  dirty_from_ = 0;
}

TileRow::TileRow(QAbstractItemModel* source, TileLayout::Spec spec,
                 QObject* parent)
    : QAbstractListModel(parent), source_(source), spec_(std::move(spec)) {}

int TileRow::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : count();
}

QVariant TileRow::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() >= count() || !source_) return {};
  const int tile = index.row();
  // A row about to be replaced may outlive its items for a moment.
  if (spec_.first + tile >= source_->rowCount()) return {};
  const bool sized = spec_.kind == TileLayout::Tiles;
  switch (role) {
    case kTileWidthRole:
      return spec_.widths[tile];
    case kTileHeightRole:
      return sized ? spec_.height : 0;
    case kSourceRowRole:
      return spec_.first + tile;
    case kShowDurationRole:
      return spec_.feed || spec_.widths[tile] >= kDurationMinWidth;
    default:
      return source_->data(source_->index(spec_.first + tile, 0), role);
  }
}

QHash<int, QByteArray> TileRow::roleNames() const {
  QHash<int, QByteArray> names;
  if (source_) names = source_->roleNames();
  names.insert(kTileWidthRole, "tileWidth");
  names.insert(kTileHeightRole, "tileHeight");
  names.insert(kSourceRowRole, "sourceRow");
  names.insert(kShowDurationRole, "showDuration");
  return names;
}

void TileRow::sourceChanged(int first, int last, const QList<int>& roles) {
  const int from = std::max(first, spec_.first) - spec_.first;
  const int to = std::min(last, spec_.first + count() - 1) - spec_.first;
  if (from > to) return;
  emit dataChanged(index(from), index(to), roles);
}

}  // namespace owl::presentation::ui

#include "moc_tilelayout.cpp"  // IWYU pragma: keep

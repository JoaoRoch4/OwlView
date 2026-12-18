// SPDX-License-Identifier: BSD-3-Clause

#include "playlistsearch.h"

#include <QRandomGenerator>
#include <QSettings>
#include <algorithm>
#include <numeric>
#include <vector>

#include "enumor.h"
#include "mediadb.h"
#include "mediaentry.h"
#include "mediakind.h"

namespace owl::library::playlist {

namespace {

/** The settings group of the fixed lists' orders. */
constexpr char kOrderGroup[] = "listOrder";

}  // namespace

PlaylistSearch::PlaylistSearch(QObject* parent)
    : QSortFilterProxyModel(parent) {
  connect(&scope_, &owl::library::search::TagScope::tagsChanged, this,
          &PlaylistSearch::filterAgain);
  connect(&scope_, &owl::library::search::TagScope::pathsChanged, this,
          &PlaylistSearch::scopePathsChanged);
}

void PlaylistSearch::setList(owl::library::MediaList* list) {
  if (list == list_) return;
  for (const QMetaObject::Connection& edit : std::as_const(list_edits_)) {
    disconnect(edit);
  }
  list_edits_.clear();
  list_ = list;
  files_.clear();
  setSourceModel(list);
  // What it holds changed: its files' tags are read again.
  if (list_) {
    list_edits_ = {connect(list_, &QAbstractItemModel::rowsInserted, this,
                           &PlaylistSearch::listEdited),
                   connect(list_, &QAbstractItemModel::rowsRemoved, this,
                           &PlaylistSearch::listEdited),
                   connect(list_, &QAbstractItemModel::modelReset, this,
                           &PlaylistSearch::listEdited)};
  }
  listEdited();
  emit listChanged();
}

void PlaylistSearch::setText(const QString& text) {
  const QString trimmed = text.trimmed();
  if (trimmed == text_) return;
  text_ = trimmed;
  query_ = owl::library::search::SearchQuery::parse(text_);
  // Before the filter changes: with no database the tags come at once.
  updateScope();
  filterAgain();
  emit textChanged();
}

void PlaylistSearch::listEdited() {
  scope_stale_ = true;
  updateScope();
}

void PlaylistSearch::updateScope() {
  if (text_.isEmpty() || !scope_stale_ || !list_) return;
  scope_stale_ = false;
  QStringList paths;
  for (const QUrl& source : list_->sources()) {
    if (source.isLocalFile()) paths.append(source.toLocalFile());
  }
  scope_.setPaths(paths);
}

void PlaylistSearch::filterAgain() {
  beginFilterChange();
  by_tags_ = !text_.isEmpty() && scope_.wants(query_);
  endFilterChange(QSortFilterProxyModel::Direction::Rows);
}

void PlaylistSearch::setOrderKey(const QString& key) {
  if (key == order_key_) return;
  order_key_ = key;
  files_.clear();
  sort_key_.reset();
  ascending_ = true;
  if (!key.isEmpty()) {
    QSettings settings;
    settings.beginGroup(QLatin1String(kOrderGroup));
    settings.beginGroup(key);
    const int saved = settings.value("key", -1).toInt();
    if (saved >= 0) {
      sort_key_ = owl::core::enumOr(saved, owl::library::MediaList::ByName);
      ascending_ = settings.value("ascending", true).toBool();
      seed_ = settings.value("seed", 0U).toUInt();
    }
  }
  applyOrder();
  emit orderChanged();
}

void PlaylistSearch::sortBy(owl::library::MediaList::SortKey key,
                            bool ascending) {
  if (order_key_.isEmpty()) return;
  files_.clear();  // Picked again: the files are read again.
  sort_key_ = key;
  ascending_ = ascending;
  // Each "Scramble" a new draw; the other orders keep the last one unused.
  if (key == owl::library::MediaList::ByRandom) {
    seed_ = QRandomGenerator::global()->generate();
  }
  saveOrder();
  applyOrder();
  emit orderChanged();
}

void PlaylistSearch::ownOrder() {
  if (order_key_.isEmpty() || !sort_key_) return;
  sort_key_.reset();
  ascending_ = true;
  saveOrder();
  applyOrder();
  emit orderChanged();
}

void PlaylistSearch::saveOrder() const {
  QSettings settings;
  settings.beginGroup(QLatin1String(kOrderGroup));
  if (!sort_key_) {
    settings.remove(order_key_);
    return;
  }
  settings.beginGroup(order_key_);
  settings.setValue("key", static_cast<int>(*sort_key_));
  settings.setValue("ascending", ascending_);
  settings.setValue("seed", seed_);
}

void PlaylistSearch::applyOrder() {
  // Column 0 by lessThan(), kept as the list changes (dynamicSortFilter);
  // -1 is the list's own order. Through -1 each time: sort() does nothing
  // when the column and Qt's order are the same, and the key and direction
  // live in lessThan(), which it doesn't see.
  sort(-1);
  if (sort_key_) sort(0);
}

QList<QUrl> PlaylistSearch::orderedSources() const {
  if (!list_) return {};
  if (!sort_key_) return list_->sources();
  std::vector<int> rows(static_cast<size_t>(list_->count()));
  std::iota(rows.begin(), rows.end(), 0);
  std::vector<owl::library::OrderFacts> facts;
  facts.reserve(rows.size());
  for (const int row : rows) facts.push_back(factsAt(row));
  std::ranges::stable_sort(rows, [&](int a, int b) {
    return owl::library::comesBefore(facts[static_cast<size_t>(a)],
                                     facts[static_cast<size_t>(b)], *sort_key_,
                                     ascending_);
  });
  QList<QUrl> sources;
  sources.reserve(static_cast<qsizetype>(rows.size()));
  for (const int row : rows) sources.append(list_->source(row));
  return sources;
}

QList<QUrl> PlaylistSearch::shownSources() const {
  QList<QUrl> sources;
  if (!list_) return sources;
  sources.reserve(rowCount());
  // The proxy's own rows: filtered by the search, in the order picked.
  for (int row = 0; row < rowCount(); ++row) {
    sources.append(list_->source(mapToSource(index(row, 0)).row()));
  }
  return sources;
}

owl::library::OrderFacts PlaylistSearch::factsAt(int row) const {
  const QModelIndex at = list_->index(row, 0);
  const QUrl source = at.data(owl::library::MediaList::kSourceRole).toUrl();
  const QString name = at.data(owl::library::MediaList::kNameRole).toString();
  // From the name, as an entry's (a link has none: kNone).
  const owl::media::formats::MediaKind kind =
      owl::library::database::sources::isLink(source)
          ? owl::media::formats::MediaKind::kNone
          : owl::media::formats::mediaKindOf(source.fileName());
  // ByName reads no file; the file's facts come from files_.
  owl::library::OrderFacts facts = owl::library::orderFacts(
      source, name,
      at.data(owl::library::MediaList::kDurationRole).toLongLong(), kind,
      owl::library::MediaList::ByName);
  // ByRandom: the entry's place in the draw, from its source alone, so an
  // entry added later falls somewhere in it without moving the others.
  if (sort_key_ == owl::library::MediaList::ByRandom) {
    facts.draw = static_cast<quint32>(qHash(source, seed_));
  }
  if (sort_key_ && owl::library::needsFile(*sort_key_)) {
    auto file = files_.find(source);
    if (file == files_.end()) {
      // What the walks kept (MediaDb), else the file itself, once.
      file = files_.insert(source,
                           owl::library::database::MediaDb::factsOf(source));
    }
    facts.size = file->size;
    facts.modified = file->modified;
    facts.folder = file->folder;
  }
  return facts;
}

bool PlaylistSearch::lessThan(const QModelIndex& left,
                              const QModelIndex& right) const {
  if (!list_ || !sort_key_) return left.row() < right.row();
  return owl::library::comesBefore(factsAt(left.row()), factsAt(right.row()),
                                   *sort_key_, ascending_);
}

QVariant PlaylistSearch::data(const QModelIndex& index, int role) const {
  if (role == kListRowRole) return mapToSource(index).row();
  return QSortFilterProxyModel::data(index, role);
}

QHash<int, QByteArray> PlaylistSearch::roleNames() const {
  QHash<int, QByteArray> names = QSortFilterProxyModel::roleNames();
  names.insert(kListRowRole, "listRow");
  return names;
}

bool PlaylistSearch::filterAcceptsRow(int source_row,
                                      const QModelIndex& source_parent) const {
  if (text_.isEmpty() || !list_) return true;
  const QModelIndex entry = list_->index(source_row, 0, source_parent);
  const QString name =
      entry.data(owl::library::MediaList::kNameRole).toString();
  if (!by_tags_) return name.contains(text_, Qt::CaseInsensitive);
  // A filter narrows: every term met (the `~` ones as one), none excluded.
  const QUrl source = entry.data(owl::library::MediaList::kSourceRole).toUrl();
  return scope_.matches(source.isLocalFile() ? source.toLocalFile() : QString(),
                        name, query_, query_.termCount());
}

bool PlaylistSearch::canReorder() const {
  return list_ && list_->reorderable() && text_.isEmpty() &&
         !sort_key_.has_value();
}

void PlaylistSearch::move(int from, int to) {
  if (!canReorder()) return;
  const int count = rowCount();
  if (from < 0 || to < 0 || from >= count || to >= count) return;
  // Every entry shows, so the rows are the list's; read them anyway.
  list_->move(data(index(from, 0), kListRowRole).toInt(),
              data(index(to, 0), kListRowRole).toInt());
}

}  // namespace owl::library::playlist

#include "moc_playlistsearch.cpp"  // IWYU pragma: keep

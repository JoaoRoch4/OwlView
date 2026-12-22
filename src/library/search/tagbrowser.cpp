// SPDX-License-Identifier: BSD-3-Clause

#include "tagbrowser.h"

#include <owl/async/registry.h>

#include <QSet>
#include <algorithm>
#include <array>
#include <rfl/json.hpp>
#include <utility>

#include "mediadb.h"
#include "owl/external/qt/core/naturalorder.h"
#include "qtreflect.h"
#include "searchquery.h"
#include "statecodec.h"
#include "tagcache.h"

namespace owl::library::search {

namespace {

namespace db = owl::library::database;
namespace qcore = owl::external::qt::core;

/** The chips, in the design's order: all, general, then the namespaces. */
constexpr std::array kSpaces = {
    QLatin1StringView("all"),       QLatin1StringView("general"),
    QLatin1StringView("character"), QLatin1StringView("series"),
    QLatin1StringView("creator"),   QLatin1StringView("meta"),
    QLatin1StringView("rating")};

/** What `tagwindow.json` keeps: the order and the chip. */
struct TagWindowState {
  bool byName = false;
  QString space;
};

/** A tag's key in the marks: its namespace and name. */
QString keyOf(const QString& ns, const QString& name) {
  return ns + QChar(0x1f) + name;
}

/** Whether tag belongs to the chip space. */
bool inSpace(const db::TagEntry& tag, const QString& space) {
  if (space == QLatin1String("all")) return true;
  if (space == QLatin1String("general")) return tag.ns.isEmpty();
  return tag.ns == space;
}

/** A tag as the search reads it: `ns:name`, or the name for a general one. */
QString termOf(const QString& ns, const QString& name) {
  return ns.isEmpty() ? name : ns + QLatin1Char(':') + name;
}

}  // namespace

TagBrowser::TagBrowser(QObject* parent)
    : QAbstractListModel(parent),
      space_(QStringLiteral("all")),
      state_(QStringLiteral("tagwindow.json")) {
  if (state_.exists()) {
    const auto read = owl::core::readState<TagWindowState>(state_);
    if (read) {
      by_name_ = read->byName;
      if (std::ranges::find(kSpaces, read->space) != kSpaces.end()) {
        space_ = read->space;
      }
    }
  }
  state_.setSnapshot([this] {
    const TagWindowState state{by_name_, space_};
    return owl::core::writeState(state);
  });
}

TagBrowser::~TagBrowser() {
  thread_.close();
  owl::core::ModalThread::finishAll();
}

void TagBrowser::closed() { thread_.close(); }

int TagBrowser::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant TagBrowser::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() >= rows_.size()) return {};
  const qsizetype at = rows_[index.row()];
  const db::TagEntry& tag = all_[at];
  switch (role) {
    case NameRole:
      return tag.name;
    case LabelRole:
      return QString(tag.name).replace(QLatin1Char('_'), QLatin1Char(' '));
    case NsRole:
      return tag.ns;
    case UsesRole:
      return tag.uses;
    case MarkRole:
      return markOf(at);
    default:
      return {};
  }
}

QHash<int, QByteArray> TagBrowser::roleNames() const {
  return {{NameRole, "name"},
          {LabelRole, "label"},
          {NsRole, "ns"},
          {UsesRole, "uses"},
          {MarkRole, "mark"}};
}

void TagBrowser::setFilter(const QString& filter) {
  if (filter == filter_) return;
  filter_ = filter;
  needle_ =
      filter.trimmed().toLower().replace(QLatin1Char(' '), QLatin1Char('_'));
  filterRows();
}

void TagBrowser::setByName(bool by_name) {
  if (by_name == by_name_) return;
  by_name_ = by_name;
  state_.markDirty();
  sortAll();
  filterRows();
}

void TagBrowser::setSpace(const QString& space) {
  if (space == space_ || std::ranges::find(kSpaces, space) == kSpaces.end()) {
    return;
  }
  space_ = space;
  state_.markDirty();
  filterRows();
}

QList<TagSpace> TagBrowser::spaces() const {
  QList<TagSpace> chips;
  for (const QLatin1StringView id : kSpaces) {
    const QString space(id);
    const auto count = std::ranges::count_if(
        all_, [&](const db::TagEntry& tag) { return inSpace(tag, space); });
    chips.append({space, static_cast<int>(count), space == space_});
  }
  return chips;
}

void TagBrowser::load() {
  const int generation = ++generation_;
  if (!loaded_ && !loading_) {
    loading_ = true;
    emit loadingChanged();
  }
  db::TagCache* const cache = db::TagCache::instance();
  const QString cache_path = cache != nullptr ? cache->path() : QString();
  db::MediaDb* const media = db::MediaDb::instance();
  // The answers come back on the GUI thread; the destructor waits for the
  // thread, so this is alive while it reads.
  const auto post = [this, generation](const QList<db::TagEntry>& tags) {
    QMetaObject::invokeMethod(
        this, [this, generation, tags] { take(generation, tags); },
        Qt::QueuedConnection);
  };
  thread_.post([post, cache, cache_path, media] {
    std::optional<db::TagCacheFile> file;
    if (!cache_path.isEmpty()) {
      file = db::TagCache::read(cache_path);
      if (file) post(QList<db::TagEntry>(file->tags.begin(), file->tags.end()));
    }
    if (media == nullptr) {
      if (!file) post({});
      return;
    }
    // The cache is the database's: done. Late, missing or broken: the
    // database, and the cache made again.
    if (file && file->stamp == media->tagStamp()) return;
    // The window closed meanwhile: the next opening reads them.
    if (owl::async::asked_to_die()) return;
    post(media->allTags());
    if (cache != nullptr) cache->refresh();
  });
}

void TagBrowser::take(int generation,
                      QList<owl::library::database::TagEntry> tags) {
  if (generation != generation_) return;
  setTags(std::move(tags));
}

void TagBrowser::setTags(QList<owl::library::database::TagEntry> tags) {
  all_ = std::move(tags);
  sortAll();
  loaded_ = true;
  if (waiting_begin_) {
    const QString text = *std::exchange(waiting_begin_, std::nullopt);
    markFrom(text);
  }
  filterRows();
  if (loading_) {
    loading_ = false;
    emit loadingChanged();
  }
}

void TagBrowser::begin(const QString& barText) {
  marks_.clear();
  picked_.clear();
  kept_.clear();
  if (loaded_) {
    markFrom(barText);
  } else {
    waiting_begin_ = barText;
  }
  if (!rows_.isEmpty()) {
    emit dataChanged(index(0), index(static_cast<int>(rows_.size()) - 1),
                     {MarkRole});
  }
  emit pickedChanged();
}

void TagBrowser::markFrom(const QString& barText) {
  for (const QString& word :
       barText.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
    // The search's own reading of the word: its namespace, its `-`.
    const SearchQuery query = SearchQuery::parse(word);
    const Term* term = nullptr;
    bool excluded = false;
    if (query.plain.size() == 1 && query.excluded.isEmpty() &&
        query.anyOf.isEmpty()) {
      term = &query.plain.front();
    } else if (query.excluded.size() == 1 && query.plain.isEmpty() &&
               query.anyOf.isEmpty()) {
      term = &query.excluded.front();
      excluded = true;
    }
    bool marked = false;
    if (term != nullptr && !term->prefix) {
      // A term without a namespace finds the name in any of them, as the
      // search does: all of them marked.
      for (qsizetype at = 0; at < all_.size(); ++at) {
        const db::TagEntry& tag = all_[at];
        if (tag.name != term->name ||
            (!term->ns.isEmpty() && tag.ns != term->ns)) {
          continue;
        }
        if (markOf(at) == kLoose) setMark(at, excluded ? kExcluded : kIncluded);
        marked = true;
      }
    }
    if (!marked) kept_.append(word);
  }
}

int TagBrowser::markOf(qsizetype at) const {
  return marks_.value(keyOf(all_[at].ns, all_[at].name), kLoose);
}

void TagBrowser::setMark(qsizetype at, int mark) {
  const db::TagEntry& tag = all_[at];
  const QString key = keyOf(tag.ns, tag.name);
  const auto same = [&](const PickedTag& one) {
    return one.ns == tag.ns && one.name == tag.name;
  };
  if (mark == kLoose) {
    marks_.remove(key);
    picked_.removeIf(same);
    return;
  }
  marks_.insert(key, mark);
  const auto found = std::ranges::find_if(picked_, same);
  if (found == picked_.end()) {
    picked_.append({tag.name, tag.ns, mark == kExcluded});
  } else {
    found->excluded = mark == kExcluded;
  }
}

void TagBrowser::cycle(int row) {
  if (row < 0 || row >= rows_.size()) return;
  const qsizetype at = rows_[row];
  setMark(at, (markOf(at) + 1) % 3);
  emit dataChanged(index(row), index(row), {MarkRole});
  emit pickedChanged();
}

void TagBrowser::clear() { begin({}); }

QString TagBrowser::searchText() const {
  QStringList words = kept_;
  // A name marked in every namespace it has, the same way, goes once and
  // bare: the search finds it in all of them (as the bar had it).
  QSet<QString> written;
  for (const bool excluded : {false, true}) {
    for (const PickedTag& tag : picked_) {
      if (tag.excluded != excluded) continue;
      const auto with_name = std::ranges::count_if(
          all_, [&](const db::TagEntry& one) { return one.name == tag.name; });
      const auto marked_so =
          std::ranges::count_if(picked_, [&](const PickedTag& one) {
            return one.name == tag.name && one.excluded == excluded;
          });
      const bool bare = with_name > 1 && marked_so == with_name;
      const QString term = bare ? tag.name : termOf(tag.ns, tag.name);
      QString word = term;
      if (excluded) word.prepend(QLatin1Char('-'));
      if (written.contains(word)) continue;
      written.insert(word);
      words.append(word);
    }
  }
  return words.join(QLatin1Char(' '));
}

void TagBrowser::sortAll() {
  if (by_name_) {
    std::ranges::stable_sort(
        all_, [](const db::TagEntry& a, const db::TagEntry& b) {
          const int names = qcore::naturalCompare(a.name, b.name);
          return names != 0 ? names < 0 : a.ns < b.ns;
        });
  } else {
    std::ranges::stable_sort(
        all_, [](const db::TagEntry& a, const db::TagEntry& b) {
          if (a.uses != b.uses) return a.uses > b.uses;
          const int names = qcore::naturalCompare(a.name, b.name);
          return names != 0 ? names < 0 : a.ns < b.ns;
        });
  }
}

void TagBrowser::filterRows() {
  beginResetModel();
  rows_.clear();
  for (qsizetype at = 0; at < all_.size(); ++at) {
    const db::TagEntry& tag = all_[at];
    if (!inSpace(tag, space_)) continue;
    if (!needle_.isEmpty() && !tag.name.contains(needle_)) continue;
    rows_.append(at);
  }
  endResetModel();
  emit listChanged();
}

}  // namespace owl::library::search

#include "moc_tagbrowser.cpp"  // IWYU pragma: keep

// SPDX-License-Identifier: BSD-3-Clause

#include "homefeed.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QRandomGenerator>
#include <algorithm>
#include <random>

#include "applogcalls.h"
#include "enumor.h"
#include "homeviewmodes.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "medialist.h"
#include "owl/external/qt/core/naturalorder.h"
#include "resolutionname.h"
#include "searchquery.h"
#include "searchscore.h"
#include "searchservice.h"
#include "settingswriter.h"
#include "thumbservice.h"
#include "timetext.h"

namespace owl::library::home {

namespace {

namespace qcore = owl::external::qt::core;

/** The masonry's most columns chosen (HomeFeed::columns). */
constexpr int kMaxColumns = 4;

/** A rebuild this long or longer is logged (a quarter of a 60 Hz frame). */
constexpr qint64 kSlowRebuildMs = 4;
constexpr int kContinueCount = 20;
constexpr int kRecentCount = 20;
constexpr int kNewCount = 2; /**< NEW on the newest of Recently added. */
constexpr qsizetype kRecommendedCount = 8;
constexpr int kNewDays = 7; /**< A folder is new with a file this recent. */
constexpr qint64 kWalkEverySeconds = 30;
constexpr qsizetype kSearchLimit = 500;

/**
 * Whether a medium named file_name is of kind, the search's filter ("" any;
 * "animated" takes GIFs and videos too, as MediaDb::candidates() does).
 */
bool kindFits(const QString& kind, const QString& file_name) {
  if (kind.isEmpty()) return true;
  const QString its = owl::library::database::MediaDb::kindOf(file_name);
  if (kind == QLatin1String("animated")) {
    return its == QLatin1String("gif") || its == QLatin1String("video");
  }
  return its == kind;
}

/** Where a playlist entry is: its folder's name, a link's host. */
QString placeOf(const QUrl& source) {
  if (source.isLocalFile()) {
    return QFileInfo(QFileInfo(source.toLocalFile()).absolutePath()).fileName();
  }
  return source.host();
}

}  // namespace

HomeFeed::HomeFeed(QObject* parent)
    : QObject(parent),
      now_([] { return QDateTime::currentDateTime(); }),
      all_media_(new HomeStream(this)),
      folder_list_(new HomeStream(this)),
      folder_files_(new HomeStream(this)),
      search_results_(new HomeStream(this)),
      recommended_stream_(new HomeStream(this)),
      search_service_(new owl::library::search::SearchService(this)) {
  connect(search_service_, &owl::library::search::SearchService::found, this,
          &HomeFeed::databaseFound);
  // A page shown asks for its facts (the lengths and shapes of its tiles).
  for (HomeStream* stream : {all_media_, folder_files_, search_results_}) {
    connect(stream, &HomeStream::countChanged, this,
            [this, stream] { wantShown(stream); });
  }
  settings_.beginGroup("home");
  sort_ = owl::core::enumOr(settings_.value("sort", ByDate).toInt(), ByDate);
  ascending_ = settings_.value("ascending", false).toBool();
  views_ = new HomeViewModes(this);
  columns_ = std::clamp(settings_.value("columns", 0).toInt(), 0, kMaxColumns);
  view_ = owl::core::enumOr(
      settings_.value("view", owl::presentation::ui::TileLayout::Double)
          .toInt(),
      owl::presentation::ui::TileLayout::Double);
  if (view_ == owl::presentation::ui::TileLayout::Single ||
      view_ == owl::presentation::ui::TileLayout::Two) {
    // One column and Two columns of before (2026-12-15): the masonry in one
    // or two columns, kept so at once (a column count chosen later would
    // otherwise meet the old view again at the next run).
    const auto old = view_;
    view_ = owl::presentation::ui::TileLayout::Masonry;
    columns_ = old == owl::presentation::ui::TileLayout::Single ? 1 : 2;
    owl::core::SettingsWriter::write(QStringLiteral("home/view"),
                                     static_cast<int>(view_));
    owl::core::SettingsWriter::write(QStringLiteral("home/columns"), columns_);
  }
  names_ = settings_.value("names", false).toBool();
  bare_ = settings_.value("bare", false).toBool();
  scramble_seed_ = QRandomGenerator::global()->generate();
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    connect(thumbs, &owl::media::thumbs::ThumbService::factsChanged, this,
            &HomeFeed::factsChanged);
  }
  setIndex(owl::library::database::MediaIndex::instance());
  if (qGuiApp) {
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
              if (active_ && state == Qt::ApplicationActive) refresh();
            });
  }
}

void HomeFeed::setActive(bool active) {
  if (active == active_) return;
  active_ = active;
  emit activeChanged();
  if (active_) refresh();
}

void HomeFeed::sortBy(HomeFeed::SortKey key, bool ascending) {
  // Scrambled deals a new order at each choice; the others only change.
  if (key == Scrambled) scramble_seed_ = QRandomGenerator::global()->generate();
  if (key == sort_ && ascending == ascending_ && key != Scrambled) return;
  sort_ = key;
  ascending_ = ascending;
  // On the settings writer, not here: QSettings would sync on this (the
  // GUI) thread.
  owl::core::SettingsWriter::write(QStringLiteral("home/sort"),
                                   static_cast<int>(sort_));
  owl::core::SettingsWriter::write(QStringLiteral("home/ascending"),
                                   ascending_);
  emit sortChanged();
  all_stale_ = true;
  rebuild(true);
}

void HomeFeed::setView(owl::presentation::ui::TileLayout::ViewMode view) {
  using owl::presentation::ui::TileLayout;
  // One column and Two columns of before: the masonry's columns now.
  if (view == TileLayout::Single || view == TileLayout::Two) {
    setColumns(view == TileLayout::Single ? 1 : 2);
    view = TileLayout::Masonry;
  }
  if (view == view_) return;
  const int shown = masonryColumns();
  view_ = view;
  owl::core::SettingsWriter::write(QStringLiteral("home/view"),
                                   static_cast<int>(view_));
  emit viewChanged();
  if (masonryColumns() != shown) emit masonryColumnsChanged();
}

void HomeFeed::setColumns(int columns) {
  if (columns < 0 || columns > kMaxColumns || columns == columns_) return;
  const int shown = masonryColumns();
  columns_ = columns;
  owl::core::SettingsWriter::write(QStringLiteral("home/columns"), columns_);
  emit columnsChanged();
  if (masonryColumns() != shown) emit masonryColumnsChanged();
}

void HomeFeed::setUpright(bool upright) {
  if (upright == upright_) return;
  const int shown = masonryColumns();
  upright_ = upright;
  emit uprightChanged();
  if (masonryColumns() != shown) emit masonryColumnsChanged();
}

bool HomeFeed::masonry() const {
  return view_ == owl::presentation::ui::TileLayout::Masonry;
}

int HomeFeed::masonryColumns() const {
  if (!masonry()) return 0;
  // Two to four columns on a screen on its side would be huge pictures: as
  // many as fit instead, the choice kept for upright again. One stays one.
  return columns_ > 1 && !upright_ ? 0 : columns_;
}

void HomeFeed::setNames(bool names) {
  if (names == names_) return;
  names_ = names;
  owl::core::SettingsWriter::write(QStringLiteral("home/names"), names_);
  emit namesChanged();
}

void HomeFeed::setBare(bool bare) {
  if (bare == bare_) return;
  bare_ = bare;
  owl::core::SettingsWriter::write(QStringLiteral("home/bare"), bare_);
  emit bareChanged();
}

void HomeFeed::nextView() { views_->next(); }

QList<HomeItem> HomeFeed::sorted(QList<Sortable> files) const {
  if (sort_ == Scrambled) {
    std::mt19937 random(scramble_seed_);
    std::ranges::shuffle(files, random);
  } else {
    // The key in the order asked, what is unknown last, then by name.
    const auto before = [this](const Sortable& a, const Sortable& b) {
      const auto by = [this](const auto& x, const auto& y) -> int {
        const int order = x < y ? -1 : y < x ? 1 : 0;
        return ascending_ ? order : -order;
      };
      int order = 0;
      switch (sort_) {
        case ByDate:
          if (a.modified.isValid() != b.modified.isValid()) {
            return a.modified.isValid();
          }
          order = by(a.modified, b.modified);
          break;
        case BySize:
          if ((a.size >= 0) != (b.size >= 0)) return a.size >= 0;
          order = by(a.size, b.size);
          break;
        case ByType:
          order =
              by(static_cast<int>(a.item.kind), static_cast<int>(b.item.kind));
          if (order == 0) order = by(a.item.ext, b.item.ext);
          break;
        case ByName:
          order = qcore::naturalCompare(a.item.name, b.item.name);
          if (!ascending_) order = -order;
          break;
        case Scrambled:
          break;
      }
      if (order != 0) return order < 0;
      return qcore::naturalCompare(a.item.name, b.item.name) < 0;
    };
    std::ranges::stable_sort(files, before);
  }
  QList<HomeItem> items;
  items.reserve(files.size());
  for (Sortable& file : files) items.append(std::move(file.item));
  return items;
}

void HomeFeed::sortFolders(QList<HomeFolder>& folders) const {
  // They come with the newest file's first: that is ByDate's order.
  if (sort_ == ByDate) {
    if (ascending_) std::ranges::reverse(folders);
    return;
  }
  if (sort_ == Scrambled) {
    std::mt19937 random(scramble_seed_);
    std::ranges::shuffle(folders, random);
    return;
  }
  std::ranges::stable_sort(
      folders, [this](const HomeFolder& a, const HomeFolder& b) {
        int order = 0;
        if (sort_ == BySize) {
          order = a.size_bytes < b.size_bytes   ? -1
                  : b.size_bytes < a.size_bytes ? 1
                                                : 0;
        }
        if (order == 0) {
          order = qcore::naturalCompare(a.name, b.name);  // ByName, ByType.
        }
        return ascending_ ? order < 0 : order > 0;
      });
}

void HomeFeed::setLists(owl::library::MediaLists* lists) {
  if (lists == lists_) return;
  lists_ = lists;
  emit listsChanged();
  rebuild();
}

void HomeFeed::setPositions(PositionBook* positions) {
  if (positions == positions_) return;
  positions_ = positions;
  emit positionsChanged();
  rebuild();
}

void HomeFeed::setIndex(owl::library::database::MediaIndex* index) {
  disconnect(index_connection_);
  index_ = index;
  last_walk_ = QDateTime();
  if (index_) {
    index_connection_ =
        connect(index_, &owl::library::database::MediaIndex::changed, this,
                &HomeFeed::indexChanged);
  }
  indexChanged();
}

void HomeFeed::setNowForTesting(const QDateTime& now) {
  now_ = [now] { return now; };
}

QString HomeFeed::dayText(const QDate& day, const QDate& today) {
  if (day == today) return tr("Today");
  if (day == today.addDays(-1)) return tr("Yesterday");
  // English, as the rest of the text until the translation (TODO.md).
  const QLocale english(QLocale::English);
  return day.year() == today.year()
             ? english.toString(day, QStringLiteral("MMM d"))
             : english.toString(day, QStringLiteral("MMM d, yyyy"));
}

QString HomeFeed::clock(qint64 ms) {
  return owl::presentation::ui::clockText(ms);
}

QString HomeFeed::sizeText(qint64 bytes) {
  constexpr qint64 kKilobyte = 1024;
  constexpr qint64 kMegabyte = kKilobyte * 1024;
  // Under a megabyte the design's "0 MB" said nothing: kilobytes, rounded up.
  if (bytes < kMegabyte) {
    return tr("%1 KB").arg((std::max<qint64>(bytes, 0) + kKilobyte - 1) /
                           kKilobyte);
  }
  const double megabytes =
      static_cast<double>(bytes) / static_cast<double>(kMegabyte);
  return megabytes >= 1024 ? tr("%1 GB").arg(megabytes / 1024, 0, 'f', 1)
                           : tr("%1 MB").arg(qRound64(megabytes));
}

QString HomeFeed::playlistSummary(int count, qint64 duration_ms) const {
  const QString items = count == 1 ? tr("1 item") : tr("%1 items").arg(count);
  return duration_ms > 0 ? tr("%1 · %2").arg(items, clock(duration_ms)) : items;
}

void HomeFeed::showFolder(const QUrl& folder) {
  open_folder_ = folder;
  folder_files_->setItems(folder.isEmpty() ? QList<HomeItem>()
                                           : this->folder(folder));
}

void HomeFeed::searchFor(const QString& text) {
  search_text_ = text;
  searching_ = true;
  found_.clear();
  excluded_paths_.clear();
  composeSearch();
  askDatabase();
}

void HomeFeed::endSearch() {
  searching_ = false;
  search_text_.clear();
  found_.clear();
  excluded_paths_.clear();
  search_service_->cancel();
  search_results_->setItems({});
  title_matches_ = 0;
  emit searchResultsChanged();
}

void HomeFeed::setSearchKind(const QString& kind) {
  if (kind == search_kind_) return;
  search_kind_ = kind;
  emit searchKindChanged();
  if (!searching_) return;
  // The database's last answer was for another kind.
  found_.clear();
  excluded_paths_.clear();
  composeSearch();
  askDatabase();
}

void HomeFeed::setMinTerms(int count) {
  count = std::max(count, owl::library::search::SearchQuery::kLiteral);
  if (count == min_terms_) return;
  min_terms_ = count;
  emit minTermsChanged();
  if (!searching_) return;
  found_.clear();
  excluded_paths_.clear();
  composeSearch();
  askDatabase();
}

void HomeFeed::askDatabase() {
  // Exclusions alone look for nothing, but the database still says which
  // media they exclude by a tag (composeSearch leaves them out).
  const owl::library::search::SearchQuery query =
      owl::library::search::SearchQuery::forMode(search_text_, min_terms_);
  if (!query.isSearch() && query.excluded.isEmpty()) {
    search_service_->cancel();
    return;
  }
  search_service_->search(search_text_, search_kind_, min_terms_);
}

void HomeFeed::databaseFound(const QList<owl::library::search::Scored>& results,
                             const QStringList& excluded) {
  if (!searching_) return;
  found_ = results;
  excluded_paths_ = QSet<QString>(excluded.cbegin(), excluded.cend());
  composeSearch();
}

void HomeFeed::composeSearch() {
  const owl::library::search::SearchQuery query =
      owl::library::search::SearchQuery::forMode(search_text_, min_terms_);
  const bool terms = query.isSearch();
  // found_ comes in groups of equals (the title's first, more points
  // first): each group in the sort menu's order (sorted()).
  QList<HomeItem> titled;
  QList<HomeItem> tagged;
  QSet<QString> seen;
  for (qsizetype start = 0; start < found_.size();) {
    const owl::library::search::Scored& first = found_.at(start);
    QList<Sortable> equals;
    qsizetype end = start;
    for (; end < found_.size() && found_.at(end).byTitle == first.byTitle &&
           found_.at(end).points == first.points;
         ++end) {
      const owl::library::database::MediaDb::Candidate& medium =
          found_.at(end).candidate;
      const QUrl source = QUrl::fromLocalFile(medium.path);
      seen.insert(PositionBook::keyOf(source));
      const QString name = medium.title.isEmpty()
                               ? QFileInfo(medium.path).fileName()
                               : medium.title;
      equals.append({item(source, name, placeOf(source)),
                     medium.modified > 0
                         ? QDateTime::fromMSecsSinceEpoch(medium.modified)
                         : QDateTime(),
                     medium.size});
    }
    (first.byTitle ? titled : tagged).append(sorted(std::move(equals)));
    start = end;
  }
  // The names (the playlists' too, which the database doesn't hold), as
  // before it: the first group's, after what the database found.
  // The text without its `-` words; what they exclude stays out (the user,
  // 2026-12-18: "o - deve ocultar tudo"), by the name here and by a tag
  // through the database's paths.
  for (HomeItem& named :
       search(terms ? owl::library::search::SearchQuery::phraseOf(search_text_)
                    : QString())) {
    if (seen.contains(PositionBook::keyOf(named.source))) continue;
    if (owl::library::search::excludesTitle(named.name, query) ||
        (named.source.isLocalFile() &&
         excluded_paths_.contains(named.source.toLocalFile()))) {
      continue;
    }
    if (!kindFits(search_kind_,
                  owl::library::database::sources::nameOf(named.source))) {
      continue;
    }
    titled.append(std::move(named));
  }
  // Without terms nothing was met by a title: no headers.
  title_matches_ = terms ? static_cast<int>(titled.size()) : 0;
  titled.append(tagged);
  search_results_->setItems(titled);
  emit searchResultsChanged();
}

void HomeFeed::updateStreams(const QList<HomeFolder>& folders,
                             Streams streams) {
  if (streams == Streams::kRemake) {
    // For you's endless list: every medium indexed, its folder below. Only
    // with new media or a new order: it is the costly one.
    if (all_stale_) {
      QList<Sortable> all;
      all.reserve(media_.size());
      for (const owl::library::database::IndexedMedia& medium : media_) {
        all.append({item(medium, QFileInfo(medium.folder).fileName()),
                    medium.modified, medium.size});
      }
      all_media_->setItems(sorted(std::move(all)));
      all_stale_ = false;
    }
    // Made each time: the open folder's dates ("Today") move with the day.
    if (!open_folder_.isEmpty()) {
      folder_files_->setItems(folder(open_folder_));
    }
    if (searching_) composeSearch();
  }
  folder_list_->setFolders(folders);
}

void HomeFeed::wantShown(const HomeStream* stream) const {
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    thumbs->want(stream->shownSources());
  }
}

QList<HomeItem> HomeFeed::folder(const QUrl& folder) const {
  QList<Sortable> files;
  const QDate today = now_().date();
  const auto rows = by_folder_.constFind(QDir::cleanPath(folder.toLocalFile()));
  if (rows == by_folder_.cend()) return {};
  for (const int row : *rows) {
    const owl::library::database::IndexedMedia& medium = media_.at(row);
    files.append({item(medium, dayText(medium.modified.date(), today)),
                  medium.modified, medium.size});
  }
  return sorted(std::move(files));
}

QList<HomeItem> HomeFeed::search(const QString& text) const {
  // The first 500 found (the index's newest first, then the lists'),
  // then in the order asked.
  QList<Sortable> found;
  const QString needle = text.trimmed();
  QSet<QString> seen;
  for (const owl::library::database::IndexedMedia& medium : media_) {
    if (found.size() >= kSearchLimit) return sorted(std::move(found));
    if (!medium.name.contains(needle, Qt::CaseInsensitive)) continue;
    seen.insert(PositionBook::keyOf(medium.source));
    found.append({item(medium, QFileInfo(medium.folder).fileName()),
                  medium.modified, medium.size});
  }
  if (!lists_) return sorted(std::move(found));
  for (const owl::library::MediaList* playlist : lists_->all()) {
    for (int row = 0; row < playlist->count(); ++row) {
      if (found.size() >= kSearchLimit) return sorted(std::move(found));
      const QString name = playlist->name(row);
      if (!name.contains(needle, Qt::CaseInsensitive)) continue;
      const QUrl source = playlist->source(row);
      const QString key = PositionBook::keyOf(source);
      if (seen.contains(key)) continue;
      seen.insert(key);
      found.append({item(source, name, placeOf(source)), QDateTime(), -1});
    }
  }
  return sorted(std::move(found));
}

void HomeFeed::refresh() {
  rebuild();
  if (!index_) return;
  const QDateTime now = now_();
  // Unless the clock went back, or the last walk found nothing: it cost
  // nothing, and "All files access" may have just been granted.
  const qint64 since = last_walk_.isValid() ? last_walk_.secsTo(now) : -1;
  if (since >= 0 && since < kWalkEverySeconds && !media_.isEmpty()) return;
  last_walk_ = now;
  index_->rescan();
  setScanning(true);
}

void HomeFeed::rescan() {
  last_walk_ = QDateTime();
  refresh();
}

void HomeFeed::indexChanged() {
  QList<owl::library::database::IndexedMedia> media =
      index_ ? index_->media() : QList<owl::library::database::IndexedMedia>();
  // Every walk tells, the one refresh() asks on each return to the Home
  // too: the same files leave All media as it is.
  if (media != media_) {
    media_ = std::move(media);
    all_stale_ = true;
    by_folder_.clear();
    folder_order_.clear();
    for (int row = 0; row < media_.size(); ++row) {
      QList<int>& rows = by_folder_[media_.at(row).folder];
      if (rows.isEmpty()) folder_order_.append(media_.at(row).folder);
      rows.append(row);
    }
    if (owl::media::thumbs::ThumbService* thumbs =
            owl::media::thumbs::ThumbService::instance()) {
      QList<QUrl> sources;
      sources.reserve(media_.size());
      for (const auto& medium : std::as_const(media_)) {
        sources.append(medium.source);
      }
      thumbs->setGallery(sources);
    }
  }
  // The lists first: what reads them once the walk is over finds them done.
  rebuild();
  setScanning(index_ && index_->scanning());
  // The walk may have brought the database media the search would find.
  if (searching_) askDatabase();
}

void HomeFeed::rebuild(bool announce, Streams streams) {
  // Timed on the phone before moving it off the GUI thread (item 43 of
  // docs/otimizacoes-2026-10-25.md): logged when it costs a quarter frame.
  QElapsedTimer timer;  // Not "clock": that is the static member below.
  timer.start();
  const QDateTime now = now_();
  const QDate today = now.date();
  QSet<QString> listed;

  QList<HomeItem> watching;
  const QList<Resumable> resumable =
      positions_ ? positions_->resumable(kContinueCount) : QList<Resumable>();
  QSet<QString> watched;  // Their keys: not recommended.
  for (const Resumable& left : resumable) {
    HomeItem entry = item(left.source, nameFor(left.source), QString());
    const qint64 duration =
        left.duration_ms > 0 ? left.duration_ms : entry.duration_ms;
    if (duration > 0) {
      entry.duration_ms = duration;
      entry.chip = clock(duration);
      entry.subtitle = tr("%1 left").arg(clock(duration - left.position_ms));
      entry.progress = std::clamp(
          static_cast<double>(left.position_ms) / static_cast<double>(duration),
          0.0, 1.0);
    }
    watched.insert(PositionBook::keyOf(left.source));
    watching.append(entry);
  }
  listed.unite(watched);

  QList<HomeItem> recent;
  for (int row = 0; row < std::min<qsizetype>(kRecentCount, media_.size());
       ++row) {
    const owl::library::database::IndexedMedia& medium = media_.at(row);
    HomeItem entry = item(medium, dayText(medium.modified.date(), today));
    entry.is_new = row < kNewCount;
    listed.insert(PositionBook::keyOf(medium.source));
    recent.append(entry);
  }

  QList<HomeItem> recommended;
  QSet<QString> chosen;
  const auto take = [&](const owl::library::database::IndexedMedia& medium) {
    if (recommended.size() >= kRecommendedCount) return;
    const QString key = PositionBook::keyOf(medium.source);
    if (chosen.contains(key) || watched.contains(key) ||
        hasPosition(medium.source)) {
      return;
    }
    chosen.insert(key);
    listed.insert(key);
    recommended.append(item(medium, QFileInfo(medium.folder).fileName()));
  };
  for (const Resumable& left : resumable) {
    if (recommended.size() >= kRecommendedCount) break;
    if (!left.source.isLocalFile()) continue;
    const QFileInfo file(left.source.toLocalFile());
    const auto rows = by_folder_.constFind(file.absolutePath());
    if (rows == by_folder_.cend()) continue;
    // By name, as episodes go: the ones after it first, then the rest.
    QList<int> by_name = *rows;
    std::ranges::sort(by_name, [&](int a, int b) {
      return qcore::naturalLess(media_.at(a).name, media_.at(b).name);
    });
    const QString name = file.fileName();
    for (const int row : std::as_const(by_name)) {
      if (qcore::naturalCompare(media_.at(row).name, name) > 0) {
        take(media_.at(row));
      }
    }
    for (const int row : std::as_const(by_name)) take(media_.at(row));
  }
  for (const owl::library::database::IndexedMedia& medium : media_) {
    if (recommended.size() >= kRecommendedCount) break;
    take(medium);
  }

  QList<HomeFolder> folders;
  const QDateTime fresh_since = now.addDays(-kNewDays);
  for (const QString& path : std::as_const(folder_order_)) {
    const QList<int>& rows = by_folder_[path];
    qint64 size = 0;
    bool fresh = false;
    for (const int row : rows) {
      const owl::library::database::IndexedMedia& medium = media_.at(row);
      size += medium.size;
      // The date first: a position costs a lookup.
      fresh = fresh ||
              (medium.modified >= fresh_since && !hasPosition(medium.source));
    }
    folders.append({
        QUrl::fromLocalFile(path),
        QFileInfo(path).fileName(),
        static_cast<int>(rows.size()),
        size,
        tr("%1 · %2").arg(
            rows.size() == 1 ? tr("1 file") : tr("%1 files").arg(rows.size()),
            sizeText(size)),
        fresh,
    });
  }
  sortFolders(folders);

  // The streams follow the lists (their own rows only change in place when
  // the entries and their order stay).
  updateStreams(folders, streams);
  // With the streams: All media made again was most of the cost, and the
  // log stopped before it.
  if (const qint64 ms = timer.elapsed(); ms >= kSlowRebuildMs) {
    owl::core::applog::info(owl::core::applog::kLibrary,
                            "homefeed: rebuilt in {} ms ({} files, {} folders)",
                            ms, static_cast<long long>(media_.size()),
                            static_cast<long long>(folders.size()));
  }
  recommended_stream_->setItems(recommended);
  listed_ = listed;
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    // Their lengths and shapes, for the chips (factsChanged brings them).
    QList<QUrl> sources;
    for (const QList<HomeItem>* list : {&watching, &recent, &recommended}) {
      for (const HomeItem& entry : *list) sources.append(entry.source);
    }
    thumbs->want(sources);
  }
  if (!announce && watching == continue_watching_ &&
      recent == recently_added_ && recommended == recommended_ &&
      folders == folders_) {
    return;
  }
  continue_watching_ = watching;
  recently_added_ = recent;
  recommended_ = recommended;
  folders_ = folders;
  emit feedChanged();
}

void HomeFeed::factsChanged(const QList<QUrl>& sources) {
  if (sources.isEmpty()) return;
  // Their rows, in place, shown or not: the streams hold every file, and
  // making them all again for each batch of facts held the GUI thread while
  // the thumbnails came in (the user, 2026-12-14: "os engasgos que o app
  // da").
  const QSet<QUrl> learnt(sources.cbegin(), sources.cend());
  for (HomeStream* stream :
       {all_media_, folder_files_, search_results_, recommended_stream_}) {
    stream->updateItems(learnt, &HomeFeed::withFacts);
  }
  const bool shown = std::ranges::any_of(sources, [this](const QUrl& source) {
    return listed_.contains(PositionBook::keyOf(source));
  });
  // The short lists (their chips), only for what they show: the streams' rows
  // are done, and a scrolled All media shows thousands (listed_ held them
  // too, so each batch of facts made the lists again).
  if (shown) rebuild(false, Streams::kKeep);
}

void HomeFeed::setScanning(bool scanning) {
  if (scanning == scanning_) return;
  scanning_ = scanning;
  emit scanningChanged();
}

bool HomeFeed::hasPosition(const QUrl& source) const {
  return positions_ && positions_->at(PositionBook::keyOf(source)) > 0;
}

QString HomeFeed::nameFor(const QUrl& source) const {
  return lists_ ? lists_->nameFor(source)
                : owl::library::database::sources::nameOf(source);
}

HomeItem HomeFeed::item(const QUrl& source, const QString& name,
                        const QString& subtitle) const {
  owl::library::database::IndexedMedia medium;
  medium.source = source;
  medium.name = owl::library::database::sources::nameOf(source);
  medium.kind = owl::media::formats::mediaKindOf(medium.name);
  HomeItem entry = item(medium, subtitle);
  entry.name = name;
  return entry;
}

HomeItem HomeFeed::withFacts(const HomeItem& entry) {
  owl::media::thumbs::ThumbService::Facts facts;
  if (const owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    facts = thumbs->facts(entry.source);
  }
  HomeItem next = entry;
  next.aspect = facts.aspect;
  next.duration_ms = facts.duration_ms;
  next.chip = facts.duration_ms > 0 ? clock(facts.duration_ms) : QString();
  next.resolution =
      next.kind == owl::media::formats::ItemKind::Video
          ? owl::media::formats::resolutionName(facts.width, facts.height)
          : QString();
  return next;
}

HomeItem HomeFeed::item(const owl::library::database::IndexedMedia& medium,
                        const QString& subtitle) const {
  const bool link = medium.kind == owl::media::formats::MediaKind::kNone;
  const QString ext =
      link ? QString() : QFileInfo(medium.name).suffix().toLower();
  HomeItem entry;
  entry.source = medium.source;
  entry.name = medium.name;
  entry.subtitle = subtitle;
  entry.thumbnail = owl::media::thumbs::ThumbService::imageUrl(medium.source);
  entry.kind = owl::media::formats::itemKindOf(medium.kind);
  entry.ext = ext;
  return withFacts(entry);
}

}  // namespace owl::library::home

#include "moc_homefeed.cpp"  // IWYU pragma: keep

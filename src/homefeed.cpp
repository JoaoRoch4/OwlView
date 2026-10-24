// SPDX-License-Identifier: BSD-3-Clause

#include "homefeed.h"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <algorithm>

#include "mediakind.h"
#include "naturalorder.h"
#include "playlistmodel.h"
#include "thumbservice.h"

namespace {

constexpr int kContinueCount = 20;
constexpr int kRecentCount = 20;
constexpr int kNewCount = 2;  // NEW on the newest of Recently added.
constexpr qsizetype kRecommendedCount = 8;
constexpr int kNewDays = 7;  // A folder is new with a file this recent.
constexpr qint64 kWalkEverySeconds = 30;
constexpr qsizetype kSearchLimit = 500;

QString kindName(MediaKind kind) {
  switch (kind) {
    case MediaKind::kVideo:
      return QStringLiteral("video");
    case MediaKind::kAudio:
      return QStringLiteral("audio");
    case MediaKind::kImage:
      return QStringLiteral("image");
    case MediaKind::kNone:
      break;
  }
  // A page link (YouTube…), or a stream with no media extension.
  return QStringLiteral("link");
}

// Where a playlist entry is: its folder's name, a link's host.
QString placeOf(const QUrl& source) {
  if (source.isLocalFile()) {
    return QFileInfo(QFileInfo(source.toLocalFile()).absolutePath()).fileName();
  }
  return source.host();
}

}  // namespace

HomeFeed::HomeFeed(QObject* parent)
    : QObject(parent), now_([] { return QDateTime::currentDateTime(); }) {
  if (ThumbService* thumbs = ThumbService::instance()) {
    connect(thumbs, &ThumbService::factsChanged, this, &HomeFeed::factsChanged);
  }
  setIndex(MediaIndex::instance());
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

void HomeFeed::setLibrary(PlaylistLibrary* library) {
  if (library == library_) return;
  library_ = library;
  emit libraryChanged();
  rebuild();
}

void HomeFeed::setPositions(PositionBook* positions) {
  if (positions == positions_) return;
  positions_ = positions;
  emit positionsChanged();
  rebuild();
}

void HomeFeed::setIndex(MediaIndex* index) {
  disconnect(index_connection_);
  index_ = index;
  last_walk_ = QDateTime();
  if (index_) {
    index_connection_ =
        connect(index_, &MediaIndex::changed, this, &HomeFeed::indexChanged);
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
  const qint64 seconds = std::max<qint64>(ms, 0) / 1000;
  const qint64 hours = seconds / 3600;
  const QString rest = QStringLiteral("%1:%2")
                           .arg((seconds / 60) % 60, 2, 10, QLatin1Char('0'))
                           .arg(seconds % 60, 2, 10, QLatin1Char('0'));
  return hours > 0 ? QStringLiteral("%1:%2").arg(hours).arg(rest) : rest;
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

QVariantList HomeFeed::folder(const QUrl& folder) const {
  QVariantList files;
  const QDate today = now_().date();
  const auto rows = by_folder_.constFind(QDir::cleanPath(folder.toLocalFile()));
  if (rows == by_folder_.cend()) return files;
  for (const int row : *rows) {
    const IndexedMedia& medium = media_.at(row);
    files.append(item(medium, dayText(medium.modified.date(), today)));
  }
  return files;
}

QVariantList HomeFeed::search(const QString& text) const {
  QVariantList found;
  const QString needle = text.trimmed();
  QSet<QString> seen;
  for (const IndexedMedia& medium : media_) {
    if (found.size() >= kSearchLimit) return found;
    if (!medium.name.contains(needle, Qt::CaseInsensitive)) continue;
    seen.insert(PositionBook::keyOf(medium.source));
    found.append(item(medium, QFileInfo(medium.folder).fileName()));
  }
  if (!library_) return found;
  for (int list = 0; list < library_->count(); ++list) {
    const PlaylistModel* playlist = library_->at(list);
    for (int row = 0; row < playlist->count(); ++row) {
      if (found.size() >= kSearchLimit) return found;
      const QString name = playlist->name(row);
      if (!name.contains(needle, Qt::CaseInsensitive)) continue;
      const QUrl source = playlist->source(row);
      const QString key = PositionBook::keyOf(source);
      if (seen.contains(key)) continue;
      seen.insert(key);
      found.append(item(source, name, placeOf(source)));
    }
  }
  return found;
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

void HomeFeed::indexChanged() {
  media_ = index_ ? index_->media() : QList<IndexedMedia>();
  by_folder_.clear();
  folder_order_.clear();
  for (int row = 0; row < media_.size(); ++row) {
    QList<int>& rows = by_folder_[media_.at(row).folder];
    if (rows.isEmpty()) folder_order_.append(media_.at(row).folder);
    rows.append(row);
  }
  // The lists first: what reads them once the walk is over finds them done.
  rebuild();
  setScanning(index_ && index_->scanning());
}

void HomeFeed::rebuild() {
  const QDateTime now = now_();
  const QDate today = now.date();
  QSet<QString> listed;

  QVariantList watching;
  const QList<Resumable> resumable =
      positions_ ? positions_->resumable(kContinueCount) : QList<Resumable>();
  QSet<QString> watched;  // Their keys: not recommended.
  for (const Resumable& left : resumable) {
    QVariantMap entry = item(left.source, nameFor(left.source), QString());
    const qint64 duration =
        left.duration_ms > 0
            ? left.duration_ms
            : entry.value(QStringLiteral("durationMs")).toLongLong();
    if (duration > 0) {
      entry.insert(QStringLiteral("durationMs"), duration);
      entry.insert(QStringLiteral("chip"), clock(duration));
      entry.insert(QStringLiteral("subtitle"),
                   tr("%1 left").arg(clock(duration - left.position_ms)));
      entry.insert(QStringLiteral("progress"),
                   std::clamp(static_cast<double>(left.position_ms) /
                                  static_cast<double>(duration),
                              0.0, 1.0));
    }
    watched.insert(PositionBook::keyOf(left.source));
    watching.append(entry);
  }
  listed.unite(watched);

  QVariantList recent;
  for (int row = 0; row < std::min<qsizetype>(kRecentCount, media_.size());
       ++row) {
    const IndexedMedia& medium = media_.at(row);
    QVariantMap entry = item(medium, dayText(medium.modified.date(), today));
    entry.insert(QStringLiteral("isNew"), row < kNewCount);
    listed.insert(PositionBook::keyOf(medium.source));
    recent.append(entry);
  }

  QVariantList recommended;
  QSet<QString> chosen;
  const auto take = [&](const IndexedMedia& medium) {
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
      return naturalLess(media_.at(a).name, media_.at(b).name);
    });
    const QString name = file.fileName();
    for (const int row : std::as_const(by_name)) {
      if (naturalCompare(media_.at(row).name, name) > 0) take(media_.at(row));
    }
    for (const int row : std::as_const(by_name)) take(media_.at(row));
  }
  for (const IndexedMedia& medium : media_) {
    if (recommended.size() >= kRecommendedCount) break;
    take(medium);
  }

  QVariantList folders;
  const QDateTime fresh_since = now.addDays(-kNewDays);
  for (const QString& path : std::as_const(folder_order_)) {
    const QList<int>& rows = by_folder_[path];
    qint64 size = 0;
    bool fresh = false;
    for (const int row : rows) {
      const IndexedMedia& medium = media_.at(row);
      size += medium.size;
      // The date first: a position costs a lookup.
      fresh = fresh ||
              (medium.modified >= fresh_since && !hasPosition(medium.source));
    }
    folders.append(QVariantMap{
        {QStringLiteral("url"), QUrl::fromLocalFile(path)},
        {QStringLiteral("name"), QFileInfo(path).fileName()},
        {QStringLiteral("count"), static_cast<int>(rows.size())},
        {QStringLiteral("sizeBytes"), size},
        {QStringLiteral("summary"),
         tr("%1 · %2").arg(
             rows.size() == 1 ? tr("1 file") : tr("%1 files").arg(rows.size()),
             sizeText(size))},
        {QStringLiteral("isNew"), fresh},
    });
  }

  listed_ = listed;
  if (ThumbService* thumbs = ThumbService::instance()) {
    // Their lengths and shapes, for the chips (factsChanged brings them).
    QList<QUrl> sources;
    for (const QVariantList* list : {&watching, &recent, &recommended}) {
      for (const QVariant& entry : *list) {
        sources.append(entry.toMap().value(QStringLiteral("source")).toUrl());
      }
    }
    thumbs->want(sources);
  }
  if (watching == continue_watching_ && recent == recently_added_ &&
      recommended == recommended_ && folders == folders_) {
    return;
  }
  continue_watching_ = watching;
  recently_added_ = recent;
  recommended_ = recommended;
  folders_ = folders;
  emit feedChanged();
}

void HomeFeed::factsChanged(const QList<QUrl>& sources) {
  const bool shown = std::ranges::any_of(sources, [this](const QUrl& source) {
    return listed_.contains(PositionBook::keyOf(source));
  });
  if (shown) rebuild();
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
  if (library_) {
    for (int list = 0; list < library_->count(); ++list) {
      const PlaylistModel* playlist = library_->at(list);
      const int row = playlist->indexOf(source);
      if (row >= 0) return playlist->name(row);
    }
  }
  return PlaylistModel::nameOf(source);
}

QVariantMap HomeFeed::item(const QUrl& source, const QString& name,
                           const QString& subtitle) const {
  IndexedMedia medium;
  medium.source = source;
  medium.name = PlaylistModel::nameOf(source);
  medium.kind = mediaKindOf(medium.name);
  QVariantMap entry = item(medium, subtitle);
  entry.insert(QStringLiteral("name"), name);
  return entry;
}

QVariantMap HomeFeed::item(const IndexedMedia& medium,
                           const QString& subtitle) const {
  ThumbService::Facts facts;
  if (const ThumbService* thumbs = ThumbService::instance()) {
    facts = thumbs->facts(medium.source);
  }
  const bool link = medium.kind == MediaKind::kNone;
  const QString ext =
      link ? QString() : QFileInfo(medium.name).suffix().toLower();
  return {
      {QStringLiteral("source"), medium.source},
      {QStringLiteral("name"), medium.name},
      {QStringLiteral("subtitle"), subtitle},
      {QStringLiteral("thumbnail"), ThumbService::imageUrl(medium.source)},
      {QStringLiteral("aspect"), facts.aspect},
      {QStringLiteral("durationMs"), facts.duration_ms},
      {QStringLiteral("progress"), -1.0},
      {QStringLiteral("isNew"), false},
      {QStringLiteral("kind"), kindName(medium.kind)},
      {QStringLiteral("ext"), ext},
      {QStringLiteral("chip"),
       facts.duration_ms > 0 ? clock(facts.duration_ms) : ext.toUpper()},
  };
}

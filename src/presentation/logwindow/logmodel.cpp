// SPDX-License-Identifier: BSD-3-Clause

#include "logmodel.h"

#include <owl/log/level.h>

#include <QMetaObject>
#include <QStringList>
#include <algorithm>
#include <array>
#include <cstddef>

#include "applog.h"
#include "ringfeed.h"

namespace owl::presentation::logwindow {

namespace {

/** owl::log's levels as the window's: a trace line shows as Debug. */
constexpr std::array kLevels{
    LogModel::Debug,    // kTrace
    LogModel::Debug,    // kDebug
    LogModel::Info,     // kInfo
    LogModel::Warning,  // kWarning
    LogModel::Error,    // kError
};

/** The window's levels by name, for the clipboard. */
constexpr std::array<const char*, 4> kLevelNames{"Debug", "Info", "Warning",
                                                 "Error"};

LogModel::Level levelOf(owl::log::Level level) {
  return kLevels.at(static_cast<std::size_t>(level));
}

}  // namespace

LogModel::LogModel(QObject* parent) : LogModel(nullptr, parent) {}

LogModel::LogModel(owl::core::applog::RingFeed* feed, QObject* parent)
    : QAbstractListModel(parent),
      feed_(feed != nullptr ? feed
                            : &owl::core::applog::AppLog::instance().feed()) {
  feed_->listen(
      this,
      owl::core::applog::RingFeed::Notice::bind<&LogModel::linesCame>(*this));
  pull();  // What the ring holds already.
}

LogModel::~LogModel() {
  // From here on the log's thread queues nothing for this; a call queued
  // before goes with it (Qt drops a deleted object's posted events).
  feed_->stop(this);
}

int LogModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(shown_.size());
}

QVariant LogModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() >= shown_.size()) return {};
  const Line& line = shown_.at(index.row());
  switch (role) {
    case SeqRole:
      return line.seq;
    case TimeRole:
      return line.time.toString(QStringLiteral("HH:mm:ss.zzz"));
    case LevelRole:
      return static_cast<int>(line.level);
    case CategoryRole:
      return line.category;
    case MessageRole:
      return line.message;
    default:
      return {};
  }
}

QHash<int, QByteArray> LogModel::roleNames() const {
  return {{SeqRole, "seq"},
          {TimeRole, "time"},
          {LevelRole, "level"},
          {CategoryRole, "category"},
          {MessageRole, "message"}};
}

void LogModel::setMinimumLevel(Level level) {
  if (level == minimum_) return;
  minimum_ = level;
  rebuild();
  emit minimumLevelChanged();
}

void LogModel::setTextFilter(const QString& text) {
  if (text == text_) return;
  text_ = text;
  rebuild();
  emit textFilterChanged();
}

void LogModel::setCategoryFilter(const QString& category) {
  if (category == category_) return;
  category_ = category;
  rebuild();
  emit categoryFilterChanged();
}

void LogModel::setFollowing(bool following) {
  if (following == following_) return;
  following_ = following;
  emit followingChanged();
}

void LogModel::setCommands(owl::core::commands::AppCommands* commands) {
  if (commands == commands_) return;
  commands_ = commands;
  emit commandsChanged();
}

QString LogModel::copyShown() const {
  QStringList out;
  out.reserve(shown_.size());
  for (const Line& line : shown_) {
    out.append(QStringLiteral("%1 %2 %3: %4")
                   .arg(line.time.toString(QStringLiteral("HH:mm:ss.zzz")),
                        QLatin1StringView(kLevelNames.at(
                            static_cast<std::size_t>(line.level))),
                        line.category, line.message));
  }
  return out.join(QLatin1Char('\n'));
}

void LogModel::clear() {
  cleared_ = seen_;
  rebuild();
}

QString LogModel::run(const QString& line) {
  return commands_ ? commands_->run(line) : QStringLiteral("no commands");
}

void LogModel::linesCame() {
  // One queued read per batch: the lines that come before it runs go in it.
  if (!pending_.exchange(true)) {
    QMetaObject::invokeMethod(this, &LogModel::pull, Qt::QueuedConnection);
  }
}

void LogModel::pull() {
  pending_ = false;  // A line from now on queues another read.
  const auto lines = feed_->ring().since(seen_);
  if (lines.isEmpty()) return;
  seen_ = lines.constLast().seq;
  const int before = static_cast<int>(shown_.size());

  // The oldest go past what the ring keeps; a shown one leaves the rows.
  for (const auto& entry : lines) {
    lines_.append(Line{.seq = entry.seq,
                       .time = entry.record.time,
                       .level = levelOf(entry.record.level),
                       .category = entry.record.category,
                       .message = entry.record.message});
  }
  const qsizetype extra = lines_.size() - owl::core::applog::kRingLines;
  if (extra > 0) {
    const qint64 oldest_kept = lines_.at(extra).seq;
    lines_.remove(0, extra);
    qsizetype gone = 0;
    while (gone < shown_.size() && shown_.at(gone).seq < oldest_kept) ++gone;
    if (gone > 0) {
      beginRemoveRows({}, 0, static_cast<int>(gone) - 1);
      shown_.remove(0, gone);
      endRemoveRows();
    }
  }

  // The new lines are lines_'s tail (those still kept).
  QList<Line> added;
  const qsizetype fresh = std::min(lines.size(), lines_.size());
  for (qsizetype i = lines_.size() - fresh; i < lines_.size(); ++i) {
    if (shows(lines_.at(i))) added.append(lines_.at(i));
  }
  if (!added.isEmpty()) {
    const int first = static_cast<int>(shown_.size());
    beginInsertRows({}, first, first + static_cast<int>(added.size()) - 1);
    shown_.append(added);
    endInsertRows();
  }
  if (shown_.size() != before) emit countChanged();
}

bool LogModel::shows(const Line& line) const {
  return line.seq > cleared_ && line.level >= minimum_ &&
         (category_.isEmpty() || line.category == category_) &&
         (text_.isEmpty() ||
          line.message.contains(text_, Qt::CaseInsensitive) ||
          line.category.contains(text_, Qt::CaseInsensitive));
}

void LogModel::rebuild() {
  const qsizetype before = shown_.size();
  beginResetModel();
  shown_.clear();
  for (const Line& line : lines_) {
    if (shows(line)) shown_.append(line);
  }
  endResetModel();
  if (shown_.size() != before) emit countChanged();
}

}  // namespace owl::presentation::logwindow

#include "moc_logmodel.cpp"  // IWYU pragma: keep

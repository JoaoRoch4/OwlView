// SPDX-License-Identifier: BSD-3-Clause

#include "logmodel.h"

#include <owl/async/registry.h>
#include <owl/log/level.h>

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QMetaObject>
#include <QPointer>
#include <QStringList>
#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <utility>

#include "applog.h"
#include "filebrowser.h"
#include "logcat.h"
#include "logexport.h"
#include "logfile.h"
#include "pathaddresses.h"
#include "ringfeed.h"

namespace owl::presentation::logwindow {

namespace {

/**
 * The window's levels by their Preferences::logLevel names, in LogModel's
 * Level order.
 */
constexpr std::array kPrefsNames{
    QLatin1StringView("debug"), QLatin1StringView("info"),
    QLatin1StringView("warning"), QLatin1StringView("error")};
/** The name of no level at all: the log is off. */
constexpr QLatin1StringView kOff(owl::core::applog::AppLog::kOff);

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

/**
 * How long lines gather before they reach the list: ten updates a second
 * at most. One per line drew the list ~170 times a second under a flood
 * (perf, 2026-12-14), with delegates made and dropped every frame.
 */
constexpr int kPullMs = 100;

/** The time column's text. */
QString timeText(const QDateTime& time) {
  return time.toString(QStringLiteral("HH:mm:ss.zzz"));
}

LogModel::Level levelOf(owl::log::Level level) {
  return kLevels.at(static_cast<std::size_t>(level));
}

}  // namespace

LogModel::LogModel(QObject* parent) : LogModel(nullptr, parent) {}

LogModel::LogModel(owl::core::applog::RingFeed* feed, QObject* parent)
    : QAbstractListModel(parent),
      feed_(feed != nullptr ? feed
                            : &owl::core::applog::AppLog::instance().feed()) {
  pull_timer_.setSingleShot(true);
  pull_timer_.setInterval(kPullMs);
  connect(&pull_timer_, &QTimer::timeout, this, &LogModel::pull);
  listen();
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
      return line.time;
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

void LogModel::showFrom(const QString& name) {
  int levels = 0;
  if (name != kOff) {
    const auto* const from = std::ranges::find(kPrefsNames, name);
    if (from == kPrefsNames.end()) return;
    for (auto level = from; level != kPrefsNames.end(); ++level) {
      levels |= 1 << (level - kPrefsNames.begin());
    }
  }
  if (levels == shown_levels_) return;
  shown_levels_ = levels;
  rebuild();
  emit shownLevelsChanged();
}

QString LogModel::keptLevel() const {
  for (qsizetype level = 0; level < std::ssize(kPrefsNames); ++level) {
    if ((shown_levels_ & (1 << level)) != 0) {
      return QString(kPrefsNames.at(static_cast<std::size_t>(level)));
    }
  }
  return QString(kOff);
}

void LogModel::setLevelShown(Level level, bool shown) {
  const int bit = 1 << level;
  const int levels = shown ? shown_levels_ | bit : shown_levels_ & ~bit;
  if (levels == shown_levels_) return;
  shown_levels_ = levels;
  rebuild();
  emit shownLevelsChanged();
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
  // Back at the end: what was held while reading back goes now.
  if (following_) trimTo(owl::core::applog::kRingLines);
  emit followingChanged();
}

void LogModel::setActive(bool active) {
  if (active == active_) return;
  active_ = active;
  if (active_) {
    listen();
  } else {
    feed_->stop(this);
    pull_timer_.stop();
    thread_.close();
  }
  emit activeChanged();
}

void LogModel::listen() {
  feed_->listen(
      this,
      owl::core::applog::RingFeed::Notice::bind<&LogModel::linesCame>(*this));
  pull();  // What the ring holds already.
}

void LogModel::exportLog() {
  thread_.post([self = QPointer<LogModel>(this)] {
    const owl::async::Busy busy("export the log");
    owl::core::applog::AppLog::instance().flush();
    std::expected<QString, QString> written = owl::core::logexport::write(
        QDir(owl::storage::FileBrowser::storagePath())
            .filePath(QStringLiteral(OWL_DOWNLOAD_FOLDER)),
        owl::core::logfile::path(), owl::android::app::Logcat::dump(),
        QDateTime::currentDateTime());
    // To the application: the window may have closed, and self gone.
    QMetaObject::invokeMethod(
        QCoreApplication::instance(),
        [self, written = std::move(written)] {
          if (!self) return;
          if (written) {
            emit self->exported(*written);
          } else {
            emit self->exportFailed(written.error());
          }
        },
        Qt::QueuedConnection);
  });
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
                   .arg(line.time,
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

void LogModel::copyToClipboard() const {
  if (QClipboard* clipboard = QGuiApplication::clipboard()) {
    clipboard->setText(copyShown());
  }
}

QString LogModel::run(const QString& line) {
  if (!line.trimmed().isEmpty()) history_.append(line);
  history_at_ = history_.size();
  return commands_ ? commands_->run(line) : QStringLiteral("no commands");
}

QString LogModel::previousCommand() {
  if (history_.isEmpty()) return {};
  if (history_at_ > 0) --history_at_;
  return history_.at(history_at_);
}

QString LogModel::nextCommand() {
  if (history_at_ < history_.size()) ++history_at_;
  return history_at_ < history_.size() ? history_.at(history_at_) : QString();
}

void LogModel::linesCame() {
  // One queued read per batch: the lines that come before it runs go in it.
  if (!pending_.exchange(true)) {
    QMetaObject::invokeMethod(
        this, [this] { pull_timer_.start(); }, Qt::QueuedConnection);
  }
}

void LogModel::pull() {
  pending_ = false;  // A line from now on queues another read.
  const auto lines = feed_->ring().since(seen_);
  if (lines.isEmpty()) return;
  seen_ = lines.constLast().seq;

  for (const auto& entry : lines) {
    lines_.append(Line{.seq = entry.seq,
                       .time = timeText(entry.record.time),
                       .level = levelOf(entry.record.level),
                       .category = entry.record.category,
                       .message = entry.record.message});
  }
  // Following, the list keeps what the ring keeps. Reading back, the rows
  // above stay (removing them moves the text under a still finger) up to
  // kHeldLines; setFollowing(true) drops the rest.
  trimTo(following_ ? owl::core::applog::kRingLines : kHeldLines);

  // The new lines are lines_'s tail (those still kept).
  QList<Line> added;
  const qsizetype fresh = std::min(lines.size(), lines_.size());
  // trimTo() told the count for what it removed.
  const int kept = static_cast<int>(shown_.size());
  for (qsizetype i = lines_.size() - fresh; i < lines_.size(); ++i) {
    if (shows(lines_.at(i))) added.append(lines_.at(i));
  }
  if (!added.isEmpty()) {
    const int first = static_cast<int>(shown_.size());
    beginInsertRows({}, first, first + static_cast<int>(added.size()) - 1);
    shown_.append(added);
    endInsertRows();
  }
  if (shown_.size() != kept) emit countChanged();
}

void LogModel::trimTo(qsizetype keep) {
  const qsizetype extra = lines_.size() - keep;
  if (extra <= 0) return;
  const qint64 oldest_kept = lines_.at(extra).seq;
  lines_.remove(0, extra);
  qsizetype gone = 0;
  while (gone < shown_.size() && shown_.at(gone).seq < oldest_kept) ++gone;
  if (gone == 0) return;
  beginRemoveRows({}, 0, static_cast<int>(gone) - 1);
  shown_.remove(0, gone);
  endRemoveRows();
  emit countChanged();
}

bool LogModel::shows(const Line& line) const {
  return line.seq > cleared_ && (shown_levels_ & (1 << line.level)) != 0 &&
         // The category or one under it ("owl.bridge" takes in
         // "owl.bridge.ibh.script"), as Qt's logging rules read a name.
         (category_.isEmpty() || line.category == category_ ||
          (line.category.startsWith(category_) &&
           line.category.at(category_.size()) == u'.')) &&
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

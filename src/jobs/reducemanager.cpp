// SPDX-License-Identifier: BSD-3-Clause

#include "reducemanager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QMetaObject>
#include <QMutexLocker>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <ranges>
#include <rfl/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "addresses.h"
#include "enumor.h"
#include "fileactions.h"
#include "filebrowser.h"
#include "mediaentry.h"
#include "mediakind.h"
#include "notifications.h"
#include "preferences.h"
#include "reduce/probe.hpp"
#include "threadpriority.h"
#include "thumbservice.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>

#include "reduce/pipeline.hpp"
#endif

namespace owl::jobs {

namespace {

/** reductions.json (reflect-cpp). */
struct SavedReduction {
  std::string source;
  std::string title;
  int destination = 0; /**< ReduceManager::Destination. */
  int status = 0;      /**< ReduceManager::Status. */
  std::string detail;
  std::string output; /**< The copy's path, once done. */
};
struct SavedReductions {
  std::vector<SavedReduction> list; /**< Newest first. */
  std::map<std::string, std::string>
      copies;                        /**< Original's URL → copy's path. */
  std::vector<std::string> declined; /**< Originals' URLs. */
};

/** Where the own folder is, under the storage. */
constexpr char kOwnFolder[] = OWL_REDUCED_FOLDER;
/** The copy beside the original: "name [1080p].mp4". */
constexpr char kBesideSuffix[] = " [1080p]";

#ifdef Q_OS_ANDROID
constexpr char kService[] = OWL_JNI_CLASS("ReduceService");

QJniObject context() {
  return QJniObject(QNativeInterface::QAndroidApplication::context().object());
}
#endif

QString keyOf(const QUrl& url) { return url.toString(QUrl::FullyEncoded); }

/**
 * What QFile opens for source: a path, or the content:// URI itself (Qt's
 * Android file engine reads those).
 */
QString pathOf(const QUrl& source) {
  return source.isLocalFile() ? source.toLocalFile() : source.toString();
}

QString ownFolder() {
  return owl::storage::FileBrowser::storagePath() + QLatin1Char('/') +
         QLatin1String(kOwnFolder);
}

/**
 * The folder a job writes its .part file in, and where the copy lands: the
 * original's, or the own folder (always for a content:// source, which has
 * no folder to write in).
 */
QString workFolder(const QUrl& source, ReduceManager::Destination destination) {
  if (destination == ReduceManager::OwnFolder || !source.isLocalFile()) {
    return ownFolder();
  }
  return QFileInfo(source.toLocalFile()).absolutePath();
}

/** path, or with " (2)", " (3)"… before the extension if it is taken. */
QString unique(const QString& path) {
  if (!QFileInfo::exists(path)) return path;
  const QFileInfo file(path);
  const QString stem = file.absolutePath() + QLatin1Char('/') +
                       file.completeBaseName() + QStringLiteral(" (%1).") +
                       file.suffix();
  for (int n = 2;; ++n) {
    const QString candidate = stem.arg(n);
    if (!QFileInfo::exists(candidate)) return candidate;
  }
}

QString rate(double fps) {
  return QLocale().toString(std::round(fps * 100) / 100, 'g', 4);
}

#ifdef Q_OS_ANDROID
/** QFile for VideoReducer's engine: local paths and content:// URIs alike. */
class FileReader : public vreduce::Reader {
 public:
  explicit FileReader(const QString& path) : file_(path) {}
  bool open() { return file_.open(QIODevice::ReadOnly); }

  int read(std::uint8_t* data, int size) override {
    // QIODevice reads into a char*.
    const qint64 n = file_.read(std::bit_cast<char*>(data), size);
    return n < 0 ? -1 : static_cast<int>(n);
  }
  std::int64_t seek(std::int64_t offset, int whence) override {
    qint64 target = offset;
    if (whence == SEEK_CUR) target += file_.pos();
    if (whence == SEEK_END) target += file_.size();
    return file_.seek(target) ? target : -1;
  }
  std::int64_t size() override {
    const qint64 size = file_.size();
    return size > 0 ? size : -1;
  }

 private:
  QFile file_;
};

QString planText(const vreduce::VideoInfo& in, const vreduce::OutputPlan& out) {
  return ReduceManager::tr("%1 × %2, %3 fps → %4 × %5")
      .arg(in.w)
      .arg(in.h)
      .arg(rate(in.fps))
      .arg(out.w)
      .arg(out.h);
}

QString progressText(const vreduce::Progress& p) {
  QStringList parts;
  if (p.dur > 0) {
    parts.append(QStringLiteral("%1%").arg(
        static_cast<int>(std::min(100.0, 100 * p.pos / p.dur))));
  }
  if (p.speed > 0) {
    parts.append(
        QStringLiteral("%1×").arg(QLocale().toString(p.speed, 'f', 2)));
    if (p.dur > p.pos) {
      const int left = static_cast<int>(std::ceil((p.dur - p.pos) / p.speed));
      parts.append(left >= 60
                       ? ReduceManager::tr("%1 min left").arg((left + 59) / 60)
                       : ReduceManager::tr("%1 s left").arg(left));
    }
  }
  return parts.join(QStringLiteral(" · "));
}

QString errorText(const vreduce::Error& error) {
  const QString message = QString::fromStdString(error.message);
  if (message.startsWith(QLatin1String("no decoder for "))) {
    return ReduceManager::tr(
               "The app has no software decoder for %1 (AV1 and VP9 only "
               "decode in hardware).")
        .arg(message.mid(15).toUpper());
  }
  return ReduceManager::tr("%1 failed: %2")
      .arg(QString::fromLatin1(vreduce::name(error.stage)), message);
}
#endif

}  // namespace

ReduceManager::ReduceManager(QObject* parent)
    : QAbstractListModel(parent), file_(QStringLiteral("reductions.json")) {
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    connect(thumbs, &owl::media::thumbs::ThumbService::factsChanged, this,
            &ReduceManager::factsChanged);
  }
  load();
  // Nice 10, and the pipeline's threads and FFmpeg's, which inherit it: a
  // conversion takes every core left idle, but gives way to the player and
  // the GUI.
  thread_ = QThread::create([this] {
    owl::core::lowerThisThread();
    run();
  });
  thread_->setObjectName(QStringLiteral("reduce"));
  thread_->start();
  // Those left unfinished last time go on: the service, once the window is up.
  QTimer::singleShot(0, this, &ReduceManager::updateService);
}

ReduceManager::~ReduceManager() {
  {
    const QMutexLocker lock(&mutex_);
    quit_ = true;
    queue_.clear();
    // Or closing the app would wait for the conversion to end; it starts
    // over next time.
    if (stop_) stop_->request_stop();
  }
  wake_.wakeOne();
  thread_->wait();
  delete thread_;
}

int ReduceManager::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(entries_.size());
}

QVariant ReduceManager::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  const Entry& entry = entries_.at(index.row());
  switch (role) {
    case kTitleRole:
      return entry.title;
    case kStatusRole:
      return entry.status;
    case kProgressRole:
      return entry.progress;
    case kDetailRole:
      return entry.detail;
    case kSourceRole:
      return entry.source;
    case kOutputRole:
      return entry.output;
    case kThumbnailRole:
      return owl::media::thumbs::ThumbService::imageUrl(pictureOf(entry));
    case kAspectRole:
    case kDurationRole: {
      const owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance();
      const owl::media::thumbs::ThumbService::Facts facts =
          thumbs ? thumbs->facts(pictureOf(entry))
                 : owl::media::thumbs::ThumbService::Facts();
      return role == kAspectRole ? QVariant(facts.aspect)
                                 : QVariant(facts.duration_ms);
    }
    default:
      return QVariant();
  }
}

QHash<int, QByteArray> ReduceManager::roleNames() const {
  return {{kTitleRole, "title"},         {kStatusRole, "status"},
          {kProgressRole, "progress"},   {kDetailRole, "detail"},
          {kSourceRole, "source"},       {kOutputRole, "output"},
          {kThumbnailRole, "thumbnail"}, {kAspectRole, "aspect"},
          {kDurationRole, "duration"}};
}

void ReduceManager::setSession(owl::media::playback::PlayerSession* session) {
  if (session == session_) return;
  session_ = session;
  emit sessionChanged();
}

int ReduceManager::active() const {
  return static_cast<int>(
      std::count_if(entries_.cbegin(), entries_.cend(), [](const Entry& entry) {
        return entry.status == Queued || entry.status == Running;
      }));
}

bool ReduceManager::hasFinished() const { return active() < entries_.size(); }

bool ReduceManager::available() {
#ifdef Q_OS_ANDROID
  return true;
#else
  return false;
#endif
}

QString ReduceManager::folderName() const {
  return QString::fromLatin1(kOwnFolder);
}

void ReduceManager::reduce(const QUrl& source, Destination destination) {
  if (source.isEmpty() || !available()) return;
  const bool queued =
      std::any_of(entries_.cbegin(), entries_.cend(), [&](const Entry& entry) {
        return entry.source == source &&
               (entry.status == Queued || entry.status == Running);
      });
  if (queued) return;
  declined_.remove(keyOf(source));
  Entry entry;
  entry.id = next_id_++;
  entry.source = source;
  entry.title = owl::library::database::sources::nameOf(source);
  entry.destination = destination;
  entry.detail = tr("Waiting");
  beginInsertRows(QModelIndex(), 0, 0);
  entries_.prepend(entry);
  endInsertRows();
  enqueue(entry);
  save();
  emit countsChanged();
  owl::android::notify::askForNotifications();
  updateService();
}

void ReduceManager::decline(const QUrl& source) {
  declined_.insert(keyOf(source));
  save();
}

void ReduceManager::enqueue(const Entry& entry) {
  {
    const QMutexLocker lock(&mutex_);
    queue_.append({entry.id, entry.source, entry.destination});
  }
  wake_.wakeOne();
}

void ReduceManager::cancel(int row) {
  if (row < 0 || row >= entries_.size()) return;
  Entry& entry = entries_[row];
  if (entry.status != Queued && entry.status != Running) return;
  bool running = false;
  {
    const QMutexLocker lock(&mutex_);
    queue_.removeIf([&entry](const Job& job) { return job.id == entry.id; });
    running = running_ == entry.id;
    if (running && stop_) stop_->request_stop();
  }
  // One under way removes its .part as it ends (finish); one waiting may
  // have one left from a run the app didn't finish.
  if (!running) QFile::remove(partOf(entry.source, entry.destination));
  entry.status = Cancelled;
  entry.progress = -1;
  entry.detail = tr("Cancelled");
  emit dataChanged(index(row), index(row));
  save();
  emit countsChanged();
  updateService();
}

void ReduceManager::remove(int row) {
  if (row < 0 || row >= entries_.size()) return;
  cancel(row);
  beginRemoveRows(QModelIndex(), row, row);
  entries_.removeAt(row);
  endRemoveRows();
  save();
  emit countsChanged();
}

void ReduceManager::clearFinished() {
  for (int row = static_cast<int>(entries_.size()) - 1; row >= 0; --row) {
    const Status status = entries_.at(row).status;
    if (status == Queued || status == Running) continue;
    beginRemoveRows(QModelIndex(), row, row);
    entries_.removeAt(row);
    endRemoveRows();
  }
  save();
  emit countsChanged();
}

QUrl ReduceManager::copyOf(const QUrl& source) const {
  const QString copy = copies_.value(keyOf(source));
  return !copy.isEmpty() && QFileInfo::exists(copy) ? QUrl::fromLocalFile(copy)
                                                    : QUrl();
}

bool ReduceManager::shouldAsk(const QUrl& source) const {
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  if (prefs && !prefs->offerReduce()) return false;
  if (!available() || source.isEmpty() ||
      (!source.isLocalFile() && source.scheme() != QLatin1String("content"))) {
    return false;
  }
  if (declined_.contains(keyOf(source)) || !copyOf(source).isEmpty()) {
    return false;
  }
  return std::none_of(
      entries_.cbegin(), entries_.cend(), [&](const Entry& entry) {
        return entry.source == source &&
               (entry.status == Queued || entry.status == Running);
      });
}

bool ReduceManager::canPlaceBeside(const QUrl& source) {
  return source.isLocalFile();
}

QString ReduceManager::partOf(const QUrl& source, Destination destination) {
  // Hidden and not a video's name: the browser and the gallery skip it.
  return workFolder(source, destination) + QStringLiteral("/.") +
         owl::library::database::sources::nameOf(source) +
         QStringLiteral(".reducing.part");
}

bool ReduceManager::knownHeavy(const QUrl& source) {
  if (!available() || !source.isLocalFile() ||
      owl::media::formats::mediaKindOf(owl::library::database::sources::nameOf(
          source)) != owl::media::formats::MediaKind::kVideo) {
    return false;
  }
  const owl::media::thumbs::ThumbService* thumbs =
      owl::media::thumbs::ThumbService::instance();
  const owl::media::thumbs::ThumbService::Facts facts =
      thumbs ? thumbs->facts(source)
             : owl::media::thumbs::ThumbService::Facts();
  return facts.width > 0 && facts.height > 0 && facts.fps > 0 &&
         !vreduce::fits(facts.width, facts.height, facts.fps);
}

QList<int> ReduceManager::choicesFor(const QUrl& source) {
  const bool beside = canPlaceBeside(source);
  const owl::core::Preferences* prefs = owl::core::Preferences::instance();
  switch (prefs ? prefs->reduceDestination()
                : owl::core::Preferences::AskEachTime) {
    case owl::core::Preferences::Beside:
      if (beside) return {Beside};
      break;
    case owl::core::Preferences::Replace:
      if (beside) return {Replace};
      break;
    case owl::core::Preferences::OwnFolder:
      return {OwnFolder};
    case owl::core::Preferences::AskEachTime:
      break;
  }
  return beside ? QList<int>{Beside, Replace, OwnFolder}
                : QList<int>{OwnFolder};
}

void ReduceManager::offerIfHeavy(const QUrl& source) {
  watchHeavy(source, false);
}

void ReduceManager::reduceIfHeavy(const QUrl& source) {
  watchHeavy(source, true);
}

void ReduceManager::watchHeavy(const QUrl& source, bool automatic) {
  if (!available() || !source.isLocalFile() ||
      owl::media::formats::mediaKindOf(owl::library::database::sources::nameOf(
          source)) != owl::media::formats::MediaKind::kVideo) {
    return;
  }
  if (automatic) heavy_automatic_.insert(source);
  if (checkHeavy(source)) return;
  // Measured in the background, from the metadata (ThumbService::want);
  // factsChanged comes back here.
  heavy_pending_.insert(source);
  if (owl::media::thumbs::ThumbService* thumbs =
          owl::media::thumbs::ThumbService::instance()) {
    thumbs->want({source});
  }
}

bool ReduceManager::checkHeavy(const QUrl& source) {
  const owl::media::thumbs::ThumbService* thumbs =
      owl::media::thumbs::ThumbService::instance();
  if (!thumbs) return true;
  const owl::media::thumbs::ThumbService::Facts facts = thumbs->facts(source);
  if (facts.width <= 0 || facts.height <= 0 || facts.fps <= 0) {
    // Tried and unreadable: nothing to offer.
    if (facts.tried != 0) heavy_automatic_.remove(source);
    return facts.tried != 0;
  }
  const bool automatic = heavy_automatic_.remove(source);
  if (vreduce::fits(facts.width, facts.height, facts.fps)) return true;
  if (automatic) {
    // Asked for already: reduce() skips one queued, and a copy that exists
    // plays in its place.
    if (copyOf(source).isEmpty()) reduce(source, OwnFolder);
  } else if (shouldAsk(source)) {
    emit heavyFileFound(source, summary(facts.width, facts.height, facts.fps));
  }
  return true;
}

ReduceManager::Conversion ReduceManager::conversionOf(
    const QUrl& source) const {
  Conversion conversion;
  // reduceIfHeavy waits for ThumbService's measure.
  if (heavy_pending_.contains(source)) return conversion;
  // The newest conversion of it (the list is newest first).
  const auto entry =
      std::find_if(entries_.cbegin(), entries_.cend(),
                   [&](const Entry& item) { return item.source == source; });
  if (entry != entries_.cend()) {
    if (entry->fits) {
      conversion.stage = Conversion::kFits;
      return conversion;
    }
    conversion.stage = Conversion::kConverting;
    conversion.status = entry->status;
    conversion.progress = entry->progress;
    return conversion;
  }
  const owl::media::thumbs::ThumbService* thumbs =
      owl::media::thumbs::ThumbService::instance();
  const owl::media::thumbs::ThumbService::Facts facts =
      thumbs ? thumbs->facts(source)
             : owl::media::thumbs::ThumbService::Facts();
  const bool measured = facts.width > 0 && facts.height > 0 && facts.fps > 0;
  if (!measured && facts.tried == 0) return conversion;  // Not yet.
  if (measured && vreduce::fits(facts.width, facts.height, facts.fps)) {
    conversion.stage = Conversion::kFits;
    return conversion;
  }
  conversion.stage = Conversion::kConverting;
  if (copyOf(source).isEmpty()) {
    conversion.status = Failed;
  } else {
    conversion.status = Done;
    conversion.progress = 1;
  }
  return conversion;
}

QString ReduceManager::summary(int width, int height, double fps) {
  return tr("%1 × %2, %3 fps")
      .arg(width)
      .arg(height)
      .arg(QLocale().toString(std::round(fps * 100) / 100, 'g', 4));
}

void ReduceManager::run() {
  for (;;) {
    Job job;
    std::stop_token stop;
    {
      QMutexLocker lock(&mutex_);
      while (!quit_ && queue_.isEmpty()) wake_.wait(&mutex_);
      if (quit_) return;
      job = queue_.takeFirst();
      running_ = job.id;
      stop_ = std::make_unique<std::stop_source>();
      stop = stop_->get_token();
    }
    QMetaObject::invokeMethod(
        this,
        [this, id = job.id] {
          const int row = rowOf(id);
          if (row < 0 || entries_.at(row).status != Queued) return;
          entries_[row].status = Running;
          entries_[row].detail = tr("Opening…");
          emit dataChanged(index(row), index(row));
          updateService();
        },
        Qt::QueuedConnection);
    Outcome outcome = convert(job, stop);
    {
      const QMutexLocker lock(&mutex_);
      running_ = 0;
      if (stop_->stop_requested()) outcome.cancelled = true;
      stop_.reset();
    }
    QMetaObject::invokeMethod(
        this, [this, id = job.id, outcome] { finish(id, outcome); },
        Qt::QueuedConnection);
  }
}

ReduceManager::Outcome ReduceManager::convert(const Job& job,
                                              const std::stop_token& stop) {
  Outcome outcome;
#ifdef Q_OS_ANDROID
  QDir().mkpath(workFolder(job.source, job.destination));
  const QString name = owl::library::database::sources::nameOf(job.source);
  outcome.part = partOf(job.source, job.destination);
  auto reader = std::make_unique<FileReader>(pathOf(job.source));
  if (!reader->open()) {
    outcome.error = tr("Couldn't read the video.");
    return outcome;
  }
  vreduce::Job work;
  work.reader = std::move(reader);
  work.name = name.toStdString();
  work.out = outcome.part.toStdString();
  const auto result = vreduce::reduce(
      std::move(work),
      [&](const vreduce::VideoInfo& in, const vreduce::OutputPlan& out) {
        outcome.plan = planText(in, out);
        post(job.id,
             [plan = outcome.plan](Entry& entry) { entry.detail = plan; });
      },
      [&](const vreduce::Progress& progress) {
        post(job.id, [progress](Entry& entry) {
          entry.progress = progress.dur > 0
                               ? std::min(1.0, progress.pos / progress.dur)
                               : -1;
          entry.detail = progressText(progress);
        });
      },
      stop);
  if (!result) {
    outcome.cancelled = result.error().cancelled;
    outcome.fits = result.error().fits;
    if (!outcome.cancelled && !outcome.fits) {
      outcome.error = errorText(result.error());
    }
    if (outcome.fits) outcome.part.clear();  // Nothing was written.
  }
#else
  Q_UNUSED(job);
  Q_UNUSED(stop);
  outcome.error = tr("Converting needs Android's hardware encoder.");
#endif
  return outcome;
}

void ReduceManager::post(int id, std::function<void(Entry&)> change) {
  QMetaObject::invokeMethod(
      this,
      [this, id, change = std::move(change)] {
        const int row = rowOf(id);
        if (row < 0 || entries_.at(row).status == Cancelled) return;
        change(entries_[row]);
        emit dataChanged(index(row), index(row));
        updateService();
      },
      Qt::QueuedConnection);
}

void ReduceManager::finish(int id, const Outcome& outcome) {
  const int row = rowOf(id);
  Entry* entry = row < 0 ? nullptr : &entries_[row];
  if (outcome.cancelled || !entry || entry->status == Cancelled) {
    if (!outcome.part.isEmpty()) QFile::remove(outcome.part);
    return;
  }
  entry->progress = -1;
  if (outcome.fits) {
    entry->status = Failed;
    entry->fits = true;
    entry->detail =
        tr("Plays in hardware already (%1): nothing to do.").arg(outcome.plan);
  } else if (!outcome.error.isEmpty()) {
    if (!outcome.part.isEmpty()) QFile::remove(outcome.part);
    entry->status = Failed;
    entry->detail = outcome.error;
  } else {
    QString error;
    const QString copy = place(*entry, outcome.part, error);
    if (copy.isEmpty()) {
      QFile::remove(outcome.part);
      entry->status = Failed;
      entry->detail = error;
    } else {
      entry->status = Done;
      entry->progress = 1;
      entry->output = QUrl::fromLocalFile(copy);
      const QString size = QLocale().formattedDataSize(QFileInfo(copy).size());
      entry->detail =
          error.isEmpty() ? size : size + QStringLiteral(" · ") + error;
      if (owl::media::thumbs::ThumbService* thumbs =
              owl::media::thumbs::ThumbService::instance()) {
        thumbs->want({entry->output});
      }
    }
  }
  emit dataChanged(index(row), index(row));
  save();
  emit countsChanged();
  updateService();
}

QString ReduceManager::place(Entry& entry, const QString& part,
                             QString& error) {
  const QUrl original = entry.source;
  const QString base =
      QFileInfo(owl::library::database::sources::nameOf(original))
          .completeBaseName();
  const bool apart = entry.destination == OwnFolder || !original.isLocalFile();
  const QString folder = workFolder(original, entry.destination);
  // First a whole copy under a name of its own: from here on nothing may
  // lose it (the original may go to the trash next).
  QString target =
      unique(folder + QLatin1Char('/') + base +
             (apart ? QString() : QString::fromLatin1(kBesideSuffix)) +
             QStringLiteral(".mp4"));
  if (!QFile::rename(part, target)) {
    error =
        tr("Couldn't save the copy as “%1”.").arg(QFileInfo(target).fileName());
    return QString();
  }
  owl::media::thumbs::ThumbService* thumbs =
      owl::media::thumbs::ThumbService::instance();
  if (entry.destination == Replace && original.isLocalFile()) {
    if (owl::storage::FileActions::trashQuietly(original.toLocalFile())) {
      // The original is in the trash: the copy takes its name, else keeps
      // its own.
      const QString named =
          unique(folder + QLatin1Char('/') + base + QStringLiteral(".mp4"));
      if (QFile::rename(target, named)) {
        target = named;
      } else {
        error = tr("kept as “%1”").arg(QFileInfo(target).fileName());
      }
      const QUrl copy = QUrl::fromLocalFile(target);
      // The same name may have been the original's: its size and pages go.
      if (thumbs) thumbs->forget(copy);
      entry.source = copy;
      // The playlist and the saved positions follow it.
      if (session_) {
        session_->fileMoved(original, copy);
        session_->reloadIfCurrent(copy);
      }
      return target;
    }
    // Kept beside it instead; said under the title.
    entry.destination = Beside;
    error = tr("Android refused the trash: kept beside the original");
  }
  if (thumbs) thumbs->forget(QUrl::fromLocalFile(target));
  copies_.insert(keyOf(original), target);
  if (session_) session_->reloadIfCurrent(original);
  return target;
}

int ReduceManager::rowOf(int id) const {
  for (int row = 0; row < entries_.size(); ++row) {
    if (entries_.at(row).id == id) return row;
  }
  return -1;
}

void ReduceManager::save() {
  // Written within a second, off the GUI thread (StateFile).
  file_.markDirty();
}

void ReduceManager::load() {
  SavedReductions saved;
  if (file_.exists()) {
    // Fields a later version adds are no reason to lose the list.
    auto read = rfl::json::read<SavedReductions, rfl::DefaultIfMissing>(
        file_.load().toStdString());
    if (read) {
      saved = std::move(*read);
    } else {
      file_.setAside();
    }
  }
  // A copy on the GUI thread; the JSON is made on the writing thread.
  file_.setSnapshot([this] {
    SavedReductions state;
    for (const Entry& entry : std::as_const(entries_)) {
      // One under way at the end of the run starts over next time.
      const Status status = entry.status == Running ? Queued : entry.status;
      state.list.push_back(
          {keyOf(entry.source).toStdString(), entry.title.toStdString(),
           static_cast<int>(entry.destination), static_cast<int>(status),
           entry.detail.toStdString(),
           entry.output.toLocalFile().toStdString()});
    }
    for (auto it = copies_.cbegin(); it != copies_.cend(); ++it) {
      state.copies.emplace(it.key().toStdString(), it.value().toStdString());
    }
    for (const QString& source : std::as_const(declined_)) {
      state.declined.push_back(source.toStdString());
    }
    return owl::core::StateFile::Serializer([state = std::move(state)] {
      return QByteArray::fromStdString(rfl::json::write(state));
    });
  });
  for (const auto& [source, copy] : saved.copies) {
    const QString path = QString::fromStdString(copy);
    if (QFileInfo::exists(path)) {
      copies_.insert(QString::fromStdString(source), path);
    }
  }
  for (const std::string& source : saved.declined) {
    declined_.insert(QString::fromStdString(source));
  }
  for (const SavedReduction& item : saved.list) {
    Entry entry;
    entry.id = next_id_++;
    entry.source = QUrl(QString::fromStdString(item.source));
    entry.title = QString::fromStdString(item.title);
    entry.destination = owl::core::enumOr(item.destination, OwnFolder);
    entry.status = owl::core::enumOr(item.status, Failed);
    entry.detail = QString::fromStdString(item.detail);
    const QString output = QString::fromStdString(item.output);
    if (!output.isEmpty()) entry.output = QUrl::fromLocalFile(output);
    if (entry.status == Queued) {
      entry.detail = tr("Waiting");
    } else if (entry.status == Done) {
      entry.progress = 1;
    }
    entries_.append(entry);
  }
  // Newest first on screen; the oldest goes first.
  for (const auto& entrie : std::ranges::reverse_view(entries_)) {
    if (entrie.status == Queued) enqueue(entrie);
  }
}

void ReduceManager::updateService() {
  const int waiting = active();
#ifdef Q_OS_ANDROID
  if (waiting == 0) {
    if (service_on_) {
      QJniObject::callStaticMethod<void>(
          kService, "stop", "(Landroid/content/Context;)V", context().object());
      service_on_ = false;
    }
    return;
  }
  const auto running =
      std::find_if(entries_.cbegin(), entries_.cend(),
                   [](const Entry& entry) { return entry.status == Running; });
  const QString title = waiting > 1 ? tr("Reducing %1 videos").arg(waiting)
                                    : tr("Reducing to 1080p");
  const QString text =
      running == entries_.cend()
          ? tr("Waiting")
          : running->title + QStringLiteral(" · ") + running->detail;
  const int percent = running == entries_.cend() || running->progress < 0
                          ? -1
                          : static_cast<int>(running->progress * 100);
  const QJniObject title_string = QJniObject::fromString(title);
  const QJniObject text_string = QJniObject::fromString(text);
  if (!service_on_) {
    QJniObject::callStaticMethod<void>(
        kService, "start",
        "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;)V",
        context().object(), title_string.object<jstring>(),
        text_string.object<jstring>());
    service_on_ = true;
  }
  QJniObject::callStaticMethod<void>(
      kService, "update",
      "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;I)V",
      context().object(), title_string.object<jstring>(),
      text_string.object<jstring>(), static_cast<jint>(percent));
#else
  Q_UNUSED(waiting);
#endif
}

QUrl ReduceManager::pictureOf(const Entry& entry) {
  return entry.status == Done && !entry.output.isEmpty() ? entry.output
                                                         : entry.source;
}

void ReduceManager::factsChanged(const QList<QUrl>& sources) {
  const QSet<QUrl> changed(sources.cbegin(), sources.cend());
  heavy_pending_.removeIf([&](const QUrl& source) {
    return changed.contains(source) && checkHeavy(source);
  });
  for (int row = 0; row < entries_.size(); ++row) {
    if (!changed.contains(pictureOf(entries_.at(row)))) continue;
    emit dataChanged(index(row), index(row), {kAspectRole, kDurationRole});
  }
}

}  // namespace owl::jobs

#include "moc_reducemanager.cpp"  // IWYU pragma: keep

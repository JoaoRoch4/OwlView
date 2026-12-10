// SPDX-License-Identifier: BSD-3-Clause

#include "tagcache.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QtLogging>
#include <rfl/json.hpp>
#include <utility>

#include "mediadb.h"
#include "qtreflect.h"

namespace owl::library::database {

namespace {

TagCache* g_instance = nullptr;

}  // namespace

TagCache::TagCache(MediaDb* db, QString path)
    : db_(db), path_(std::move(path)) {
  pool_.setMaxThreadCount(1);
  g_instance = this;
}

TagCache::~TagCache() {
  stopping_.store(true);
  pool_.waitForDone();
  if (g_instance == this) g_instance = nullptr;
}

TagCache* TagCache::instance() { return g_instance; }

QString TagCache::defaultPath() {
  return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
         QStringLiteral("/tags.json");
}

void TagCache::setDelay(std::chrono::milliseconds delay) {
  delay_ms_.store(delay.count());
}

void TagCache::refresh() {
  // One waiting at a time: the writes that come meanwhile are in it.
  if (pending_.exchange(true)) return;
  pool_.start([this] {
    constexpr std::chrono::milliseconds kStep{50};
    const std::chrono::milliseconds delay{delay_ms_.load()};
    for (std::chrono::milliseconds waited{0};
         waited < delay && !stopping_.load(); waited += kStep) {
      QThread::sleep(kStep);
    }
    pending_.store(false);
    rebuild();
  });
}

void TagCache::refreshIfStale() {
  pool_.start([this] {
    const std::optional<TagCacheFile> file = read(path_);
    if (!file || db_ == nullptr || file->stamp != db_->tagStamp()) rebuild();
  });
}

void TagCache::wait() { pool_.waitForDone(); }

std::optional<TagCacheFile> TagCache::read(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return std::nullopt;
  auto parsed = rfl::json::read<TagCacheFile>(file.readAll().toStdString());
  if (!parsed || parsed->version != kTagCacheVersion) return std::nullopt;
  return std::move(*parsed);
}

bool TagCache::write(const QString& path, const TagCacheFile& file) {
  QDir().mkpath(QFileInfo(path).absolutePath());
  QSaveFile out(path);
  if (!out.open(QIODevice::WriteOnly)) return false;
  const std::string text = rfl::json::write(file);
  out.write(text.data(), static_cast<qint64>(text.size()));
  return out.commit();
}

void TagCache::rebuild() {
  if (db_ == nullptr) return;
  TagCacheFile file;
  const QList<TagEntry> tags = db_->allTags(&file.stamp);
  file.tags.assign(tags.begin(), tags.end());
  if (write(path_, file)) {
    writes_.fetch_add(1);
  } else {
    qWarning("tags.json: not written");
  }
}

}  // namespace owl::library::database

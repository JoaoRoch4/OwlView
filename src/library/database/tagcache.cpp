// SPDX-License-Identifier: BSD-3-Clause

#include "tagcache.h"

#include <owl/external/qt/async/thread.h>
#include <owl/serial/serial.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QThread>
#include <QtLogging>
#include <rfl/json.hpp>
#include <utility>

#include "applogcalls.h"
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
         QStringLiteral("/tags.bin");
}

void TagCache::setDelay(std::chrono::milliseconds delay) {
  delay_ms_.store(delay.count());
}

void TagCache::refresh() {
  // One waiting at a time: the writes that come meanwhile are in it.
  if (pending_.exchange(true)) return;
  owl::external::qt::async::start(pool_, "tags cache", [this] {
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
  owl::external::qt::async::start(pool_, "tags cache check", [this] {
    const std::optional<TagCacheFile> file = read(path_);
    if (!file || db_ == nullptr || file->stamp != db_->tagStamp()) rebuild();
  });
}

void TagCache::wait() { pool_.waitForDone(); }

std::optional<TagCacheFile> TagCache::read(const QString& path) {
  std::optional<TagCacheFile> parsed;
  static const QString kBin = QStringLiteral(".bin");
  const QString json = path.endsWith(kBin)
                           ? path.chopped(kBin.size()) + QStringLiteral(".json")
                           : QString();
  if (QFile::exists(path)) {
    // An unreadable file is set aside as <path>.bad, and made again.
    if (auto loaded = owl::serial::load<TagCacheFile>(
            QFile::encodeName(path).toStdString())) {
      parsed = std::move(*loaded);
    }
  } else if (!json.isEmpty()) {
    // The tags.json of before 2026-12-12, until the first tags.bin.
    QFile file(json);
    if (file.open(QIODevice::ReadOnly)) {
      if (auto old =
              rfl::json::read<TagCacheFile>(file.readAll().toStdString())) {
        parsed = std::move(*old);
      }
    }
  }
  if (!parsed || parsed->version != kTagCacheVersion) return std::nullopt;
  return parsed;
}

bool TagCache::write(const QString& path, const TagCacheFile& file) {
  QDir().mkpath(QFileInfo(path).absolutePath());
  const auto saved =
      owl::serial::save(QFile::encodeName(path).toStdString(), file);
  if (!saved)
    owl::core::applog::warning(owl::core::applog::kLibrary, "tags.bin: {}",
                               saved.error().message.c_str());
  return saved.has_value();
}

void TagCache::rebuild() {
  if (db_ == nullptr) return;
  TagCacheFile file;
  const QList<TagEntry> tags = db_->allTags(&file.stamp);
  file.tags.assign(tags.begin(), tags.end());
  if (write(path_, file)) {
    writes_.fetch_add(1);
  } else {
    owl::core::applog::warning(owl::core::applog::kLibrary,
                               "tags.bin: not written");
  }
}

}  // namespace owl::library::database

// SPDX-License-Identifier: BSD-3-Clause

#include "notificationart.h"

#include <owl/external/qt/async/thread.h>

#include <utility>

namespace owl::media::thumbs {

namespace {

constexpr int kThreads = 2;

}  // namespace

NotificationArt::NotificationArt(Make make, QObject* parent)
    : QObject(parent), make_(std::move(make)) {
  pool_.setMaxThreadCount(kThreads);
}

NotificationArt::~NotificationArt() {
  clear();  // What runs is no longer wanted.
  pool_.clear();
  pool_.waitForDone();
}

QByteArray NotificationArt::bytes(const QUrl& source, const QString& key) {
  quint64 ticket = 0;
  {
    const owl::core::MutexLocker lock(&mutex_);
    if (key == key_) return art_;
    if (key == making_) return {};
    making_ = key;
    ticket = ++ticket_;
  }
  owl::external::qt::async::start(
      pool_, "notification picture",
      [this, source, key, ticket] { make(source, key, ticket); });
  return {};
}

void NotificationArt::forget(const QString& key) {
  const owl::core::MutexLocker lock(&mutex_);
  if (key_ == key) key_.clear();
  if (making_ == key) {
    making_.clear();
    ++ticket_;
  }
}

void NotificationArt::clear() {
  const owl::core::MutexLocker lock(&mutex_);
  key_.clear();
  art_.clear();
  making_.clear();
  ++ticket_;
}

void NotificationArt::make(const QUrl& source, const QString& key,
                           quint64 ticket) {
  {
    // Another video is playing by now: its picture is the one to make.
    const owl::core::MutexLocker lock(&mutex_);
    if (ticket != ticket_) return;
  }
  QByteArray art = make_(key);
  {
    const owl::core::MutexLocker lock(&mutex_);
    if (ticket != ticket_) return;
    making_.clear();
    if (art.isEmpty()) return;  // Asked again once its page is written.
    key_ = key;
    art_ = std::move(art);
  }
  emit made(source);
}

}  // namespace owl::media::thumbs

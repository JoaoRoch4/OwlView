// SPDX-License-Identifier: BSD-3-Clause
// The tests' ThumbService: the real one (src/thumbservice.cpp) decodes
// through Android's MediaMetadataRetriever, libwebp and libcurl. This one
// knows only the facts a test gives it (thumbFacts()) and makes no
// pictures; instance() is null unless a test creates one.

#include "thumbservice_stub.h"

#include <QThread>

#include "thumbservice.h"

namespace owl::media::thumbs {

std::atomic<ThumbService*> ThumbService::instance_ = nullptr;
std::atomic<int> ThumbService::generation_ = 0;

ThumbService::ThumbService(QObject* parent)
    : QObject(parent), facts_file_(QStringLiteral("thumb-facts-test.json")) {
  instance_ = this;
}

ThumbService::~ThumbService() {
  ThumbService* self = this;
  instance_.compare_exchange_strong(self, nullptr);
}

ThumbService* ThumbService::instance() { return instance_; }

QUrl ThumbService::imageUrl(const QUrl& source) {
  return QUrl(
      QStringLiteral("image://thumb/") +
      QString::fromLatin1(source.toEncoded().toBase64(
          QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals)));
}

QHash<QString, ThumbService::Facts>& thumbFacts() {
  static QHash<QString, ThumbService::Facts> facts;
  return facts;
}

int& thumbFactsCalls() {
  static int calls = 0;
  return calls;
}

ThumbService::Facts ThumbService::facts(const QUrl& source) const {
  ++thumbFactsCalls();
  return thumbFacts().value(source.toString());
}

QByteArray ThumbService::pictureBytes(const QUrl& /*source*/) { return {}; }

void ThumbService::want(const QList<QUrl>& /*sources*/) {}
void ThumbService::setRemoteImage(const QUrl& /*page*/, const QUrl& /*image*/) {
}
void ThumbService::forget(const QUrl& /*source*/) {}
void ThumbService::borrowDecoder() {}
void ThumbService::returnDecoder() {}
ThumbResponse* ThumbService::respond(
    const std::shared_ptr<ThumbService>& /*self*/, const QUrl& /*source*/,
    const QSize& /*requested*/) {
  return nullptr;
}
void ThumbService::cancel(ThumbResponse* /*response*/) {}
void ThumbService::setGallery(const QList<QUrl>& /*sources*/) {}
void ThumbService::setPlaying(bool /*playing*/) {}
ThumbService::QueueState ThumbService::queueState() const { return {}; }

QList<QUrl>& thumbsMissing() {
  static QList<QUrl> missing;
  return missing;
}

QList<QUrl> ThumbService::withoutPage() const { return thumbsMissing(); }

ThumbService::PageMade ThumbService::makePage(const QUrl& /*source*/) {
  QThread::msleep(20);
  return PageMade::kMade;
}

// Counted, and told as an empty factsChanged, so a test sees the call.
void ThumbService::redoAll() {
  ++generation_;
  emit factsChanged({});
}

void ThumbLevel::redoAll() {
  if (ThumbService* thumbs = ThumbService::instance()) thumbs->redoAll();
}

QStringList& thumbScreenCalls() {
  static QStringList calls;
  return calls;
}

void ThumbLevel::raise(const QUrl& image) {
  thumbScreenCalls().append(QStringLiteral("raise ") + image.toString());
}

void ThumbLevel::lower(const QUrl& image) {
  thumbScreenCalls().append(QStringLiteral("lower ") + image.toString());
}

}  // namespace owl::media::thumbs

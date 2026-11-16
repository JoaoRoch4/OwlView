// SPDX-License-Identifier: BSD-3-Clause

#include "linkkinds.h"

LinkKinds::LinkKinds(QObject* parent)
    : QObject(parent),
      file_(QStringLiteral("links.json"), QStandardPaths::CacheLocation) {}

LinkKinds::~LinkKinds() = default;

LinkKinds::Kind LinkKinds::kindOf(const QUrl& /*link*/) const {
  return Kind::kPage;
}

void LinkKinds::learnDirect(const QUrl& /*link*/) {}

void LinkKinds::learnChallenge(const QUrl& /*link*/) {}

void LinkKinds::forget(const QUrl& /*link*/) {}

QString LinkKinds::keyOf(const QUrl& /*link*/) { return {}; }

void LinkKinds::setClockForTesting(std::function<qint64()> now) {
  now_ = std::move(now);
}

void LinkKinds::learn(const QUrl& /*link*/, Kind /*kind*/) {}

#include "moc_linkkinds.cpp"  // IWYU pragma: keep

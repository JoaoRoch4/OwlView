// SPDX-License-Identifier: BSD-3-Clause

#include "info.h"

#include <owl/external/qt/async/thread.h>

#include <QMetaObject>

namespace owl::presentation::ui {

Info::Info(QObject* parent) : QObject(parent) { pool_.setMaxThreadCount(1); }

Info::~Info() { pool_.waitForDone(); }

void Info::waitForGathering() { pool_.waitForDone(); }

void Info::setUrl(const QUrl& url) {
  if (url == url_) return;
  url_ = url;
  emit urlChanged();
  refresh();
}

void Info::refresh() {
  const int generation = ++generation_;
  if (!gathersOffThread()) {
    publish(generation, gather(url_));
    return;
  }
  if (!busy_) {
    busy_ = true;
    emit busyChanged();
  }
  owl::external::qt::async::start(
      pool_, "info page", [this, url = url_, generation] {
        const QList<InfoSection> sections = gather(url);
        QMetaObject::invokeMethod(
            this,
            [this, generation, sections] { publish(generation, sections); },
            Qt::QueuedConnection);
      });
}

void Info::publish(int generation, const QList<InfoSection>& sections) {
  // An answer a newer refresh made stale.
  if (generation != generation_) return;
  if (busy_) {
    busy_ = false;
    emit busyChanged();
  }
  if (sections == sections_) return;
  sections_ = sections;
  emit sectionsChanged();
}

}  // namespace owl::presentation::ui

#include "moc_info.cpp"  // IWYU pragma: keep

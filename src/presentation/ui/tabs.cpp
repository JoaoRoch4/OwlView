// SPDX-License-Identifier: BSD-3-Clause

#include "tabs.h"

#include <QCoreApplication>
#include <QEvent>

namespace owl::presentation::ui {

Tabs::Tabs(QObject* parent) : QObject(parent) {
  // A language switch: the titles again (eventFilter).
  if (QCoreApplication* app = QCoreApplication::instance()) {
    app->installEventFilter(this);
  }
}

Tabs::~Tabs() = default;

void Tabs::setCurrent(const QString& key) {
  if (key == current_ || indexOf(key) < 0) return;
  current_ = key;
  emit currentChanged();
  emit currentIndexChanged();
}

QString Tabs::first() const {
  return entries_.isEmpty() ? QString() : entries_.constFirst().key;
}

void Tabs::tap(const QString& key) {
  if (indexOf(key) < 0) return;
  if (key == current_) {
    emit reselected(key);
  } else {
    setCurrent(key);
  }
}

void Tabs::refresh() {
  const int index = currentIndex();
  entries_ = entriesNow();
  emit entriesChanged();
  if (indexOf(current_) < 0 && whenMissing() == Missing::First) {
    current_ = first();
    emit currentChanged();
    emit currentIndexChanged();
  } else if (currentIndex() != index) {
    emit currentIndexChanged();
  }
}

void Tabs::adopt(const QString& key) {
  if (key == current_) return;
  current_ = key;
  emit currentChanged();
  emit currentIndexChanged();
}

bool Tabs::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::LanguageChange) refresh();
  return QObject::eventFilter(watched, event);
}

int Tabs::indexOf(const QString& key) const {
  for (qsizetype i = 0; i < entries_.size(); ++i) {
    if (entries_.at(i).key == key) return static_cast<int>(i);
  }
  return -1;
}

SettingsTabs::SettingsTabs(QObject* parent) : Tabs(parent) { refresh(); }

void SettingsTabs::setConversions(bool conversions) {
  if (conversions_ == conversions) return;
  conversions_ = conversions;
  emit conversionsChanged();
  refresh();
}

QList<TabEntry> SettingsTabs::entriesNow() const {
  QList<TabEntry> entries{
      {.key = QStringLiteral("playback"), .title = tr("Playback")},
      {.key = QStringLiteral("files"), .title = tr("Files")},
      {.key = QStringLiteral("downloads"), .title = tr("Downloads")},
  };
  if (conversions_) {
    entries.append(
        {.key = QStringLiteral("conversions"), .title = tr("Conversions")});
  }
  entries.append(
      {.key = QStringLiteral("bridge"), .title = tr("Image Board Helper")});
  entries.append({.key = QStringLiteral("language"), .title = tr("Language")});
  entries.append(
      {.key = QStringLiteral("appearance"), .title = tr("Appearance")});
  entries.append(
      {.key = QStringLiteral("permissions"), .title = tr("Permissions")});
  // The log window and the log's level (2026-12-14, the log window's design).
  entries.append({.key = QStringLiteral("log"), .title = tr("Log")});
  // The icons' creators and licences (2026-12-23).
  entries.append({.key = QStringLiteral("credits"), .title = tr("Credits")});
  return entries;
}

namespace {

/** A count to show: none at 0. */
int shown(int count) { return count > 0 ? count : -1; }

}  // namespace

FileTabs::FileTabs(QObject* parent) : Tabs(parent) { refresh(); }

void FileTabs::setConversions(bool conversions) {
  if (conversions_ == conversions) return;
  conversions_ = conversions;
  emit countsChanged();
  refresh();
}

void FileTabs::setDownloadCount(int count) {
  if (download_count_ == count) return;
  download_count_ = count;
  emit countsChanged();
  refresh();
}

void FileTabs::setConversionCount(int count) {
  if (conversion_count_ == count) return;
  conversion_count_ = count;
  emit countsChanged();
  refresh();
}

QList<TabEntry> FileTabs::entriesNow() const {
  QList<TabEntry> entries{
      {.key = QStringLiteral("files"),
       .title = tr("Files"),
       .icon = QStringLiteral("folder_closed")},
      {.key = QStringLiteral("downloads"),
       .title = tr("Downloads"),
       .icon = QStringLiteral("download"),
       .count = shown(download_count_)},
  };
  if (conversions_) {
    entries.append({.key = QStringLiteral("conversions"),
                    .title = tr("Conversions"),
                    .icon = QStringLiteral("shrink"),
                    .count = shown(conversion_count_)});
  }
  return entries;
}

HomeTabs::HomeTabs(QObject* parent) : Tabs(parent) { refresh(); }

QList<TabEntry> HomeTabs::entriesNow() const {
  return {
      {.key = QStringLiteral("foryou"),
       .title = tr("For you"),
       .icon = QStringLiteral("house")},
      {.key = QStringLiteral("folders"),
       .title = tr("Folders"),
       .icon = QStringLiteral("folder_closed")},
      {.key = QStringLiteral("playlists"),
       .title = tr("Playlists"),
       .icon = QStringLiteral("playlist")},
  };
}

}  // namespace owl::presentation::ui

#include "moc_tabs.cpp"  // IWYU pragma: keep

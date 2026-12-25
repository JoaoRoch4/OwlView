// SPDX-License-Identifier: BSD-3-Clause

#include "appinfo.h"

#include <QCoreApplication>
#include <algorithm>
#include <array>
#include <cstddef>

#include "appversion.h"
#include "deviceinfo.h"

namespace owl::presentation::ui {

namespace {

/** The sections, in the window's order. */
enum Place : std::size_t {
  kInApp,
  kInPhone,
  kInSystem,
  kInGraphics,
  kInVideo,
  kInExtensions,
  kPlaces,
};

constexpr std::array<const char*, kPlaces> kTitles{
    QT_TRANSLATE_NOOP("AppInfo", "App"),
    QT_TRANSLATE_NOOP("AppInfo", "Phone"),
    QT_TRANSLATE_NOOP("AppInfo", "System"),
    QT_TRANSLATE_NOOP("AppInfo", "Graphics"),
    QT_TRANSLATE_NOOP("AppInfo", "Video"),
    QT_TRANSLATE_NOOP("AppInfo", "GPU extensions"),
};

/** A name of deviceinfo::lines(), its label and its section. */
struct Known {
  const char* name;
  const char* label;
  Place place;
};

constexpr auto kKnown = std::to_array<Known>({
    {"app", QT_TRANSLATE_NOOP("AppInfo", "Package"), kInApp},
    {"qt", QT_TRANSLATE_NOOP("AppInfo", "Qt"), kInApp},
    {"phone", QT_TRANSLATE_NOOP("AppInfo", "Model"), kInPhone},
    {"chip", QT_TRANSLATE_NOOP("AppInfo", "Chip"), kInPhone},
    {"cpu", QT_TRANSLATE_NOOP("AppInfo", "CPU"), kInPhone},
    {"memory", QT_TRANSLATE_NOOP("AppInfo", "Memory"), kInPhone},
    {"storage", QT_TRANSLATE_NOOP("AppInfo", "Storage"), kInPhone},
    {"screen", QT_TRANSLATE_NOOP("AppInfo", "Screen"), kInPhone},
    {"android", QT_TRANSLATE_NOOP("AppInfo", "Android"), kInSystem},
    {"build", QT_TRANSLATE_NOOP("AppInfo", "Build"), kInSystem},
    {"system", QT_TRANSLATE_NOOP("AppInfo", "System"), kInSystem},
    {"gpu", QT_TRANSLATE_NOOP("AppInfo", "GPU"), kInGraphics},
    {"graphics", QT_TRANSLATE_NOOP("AppInfo", "APIs"), kInGraphics},
    {"video decoders", QT_TRANSLATE_NOOP("AppInfo", "Hardware decoders"),
     kInVideo},
    {"gpu extensions", QT_TRANSLATE_NOOP("AppInfo", "Extensions"),
     kInExtensions},
});

QString words(const char* text) {
  return QCoreApplication::translate("AppInfo", text);
}

/** How this copy was compiled. */
QString built() {
#ifdef QT_NO_DEBUG
  const char* const kind = QT_TRANSLATE_NOOP("AppInfo", "Release");
#else
  const char* const kind = QT_TRANSLATE_NOOP("AppInfo", "Debug");
#endif
#ifdef __clang__
  const QString compiler = QStringLiteral("Clang %1.%2.%3")
                               .arg(__clang_major__)
                               .arg(__clang_minor__)
                               .arg(__clang_patchlevel__);
#else
  const QString compiler = QStringLiteral(__VERSION__);
#endif
  return words(kind) + QStringLiteral(", ") + compiler;
}

}  // namespace

AppInfo::~AppInfo() { waitForGathering(); }

QList<InfoSection> AppInfo::sectionsOf(const QStringList& lines) {
  std::array<InfoSection, kPlaces> all;
  for (std::size_t i = 0; i < all.size(); ++i) all[i].title = words(kTitles[i]);
  all[kInExtensions].folded = true;
  for (const QString& line : lines) {
    const qsizetype colon = line.indexOf(QStringLiteral(": "));
    if (colon <= 0) continue;
    const QString name = line.left(colon);
    const auto* const known =
        std::ranges::find_if(kKnown, [&name](const Known& one) {
          return name == QLatin1StringView(one.name);
        });
    const bool found = known != kKnown.end();
    all[found ? known->place : kInSystem].rows.append(
        {.label = found ? words(known->label) : name,
         .value = line.mid(colon + 2),
         // The user, 2026-12-24: "para acessar você tem que segurar onde
         // diz lá nas informações do app OpenGL ES".
         .demo = found && known->place == kInGraphics &&
                 line.contains(QStringLiteral("OpenGL ES"))});
  }
  QList<InfoSection> sections;
  for (const InfoSection& section : all) {
    if (!section.rows.isEmpty()) sections.append(section);
  }
  return sections;
}

QList<InfoSection> AppInfo::librarySections(const QList<Library>& libraries) {
  if (libraries.isEmpty()) return {};
  InfoSection section{.title = words(QT_TRANSLATE_NOOP("AppInfo", "Libraries")),
                      .rows = {},
                      .folded = true};
  for (const Library& library : libraries) {
    section.rows.append({.label = library.name, .value = library.version});
  }
  return {section};
}

QList<InfoSection> AppInfo::gather(const QUrl& /*url*/) {
  QList<InfoSection> sections = sectionsOf(owl::core::deviceinfo::lines());
  // Qt's line is always there, so the app's section is the first.
  sections.front().rows =
      QList<InfoRow>{{.label = words(QT_TRANSLATE_NOOP("AppInfo", "Version")),
                      .value = owl::core::appversion::version()},
                     {.label = words(QT_TRANSLATE_NOOP("AppInfo", "Compiled")),
                      .value = built()}} +
      sections.front().rows;
  return sections + librarySections(Credits::built());
}

}  // namespace owl::presentation::ui

#include "moc_appinfo.cpp"  // IWYU pragma: keep

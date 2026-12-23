// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPINFO_H
#define APPINFO_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QStringList>
#include <QUrl>

#include "credits.h"
#include "info.h"
#include "inforows.h"

namespace owl::presentation::ui {

/**
 * The home rail's technical info (the user, 2026-12-23: "Info é mais a
 * parte tecnica", "Ai poe cpu gpu memoria armazenamento modelo api tudo"):
 * the app and how it was built, the phone, its system, graphics and video,
 * and the version of each library. The words are deviceinfo::lines()'s, as
 * the log starts with them; the window (InfoWindow.qml) copies them.
 */
class AppInfo : public Info {
  Q_OBJECT
  QML_ELEMENT

 public:
  using Info::Info;
  ~AppInfo() override;

  /**
   * The device's lines ("name: value") in their sections, each section only
   * with a line of its own; a name it doesn't know goes to the system's.
   */
  static QList<InfoSection> sectionsOf(const QStringList& lines);
  /** Each library and its version, folded; no section without any. */
  static QList<InfoSection> librarySections(const QList<Library>& libraries);

 protected:
  /** Android is asked and the CPU's files read: some tens of ms. */
  bool gathersOffThread() const override { return true; }
  QList<InfoSection> gather(const QUrl& url) override;
};

}  // namespace owl::presentation::ui

#endif  // APPINFO_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef BASES_H
#define BASES_H

/**
 * @file
 * What a double stands on when its base is one of the app's own classes with
 * something left for the class below to say: here TypeScript says it.
 */

#include "double.h"
#include "info.h"
#include "tabs.h"
#include "viewmodes.h"

namespace owl::shell {

/** Tabs whose "entries" are TypeScript's; its "current" too. */
class TabsDouble : public owl::presentation::ui::Tabs, public Double {
  Q_OBJECT

 public:
  TabsDouble(QObject* parent, Quiet) : Tabs(parent) {}

  bool take(const QString& name, const QJsonValue& value) override;
  void setCurrent(const QString& key) override;

 protected:
  [[nodiscard]] QList<owl::presentation::ui::TabEntry> entriesNow()
      const override {
    return next_;
  }

 private:
  QList<owl::presentation::ui::TabEntry> next_;
};

/** Info whose sections are TypeScript's answer to "gather". */
class InfoDouble : public owl::presentation::ui::Info, public Double {
  Q_OBJECT

 public:
  InfoDouble(QObject* parent, Quiet) : Info(parent) {}
  ~InfoDouble() override { waitForGathering(); }

 protected:
  [[nodiscard]] QList<owl::presentation::ui::InfoSection> gather(
      const QUrl& url) override;
};

/** The views of a list whose "view" and "columns" are its parent's. */
class ViewsDouble : public owl::presentation::ui::ViewModes {
  Q_OBJECT

 public:
  explicit ViewsDouble(QObject* parent);

  [[nodiscard]] owl::presentation::ui::TileLayout::ViewMode mode()
      const override;
  [[nodiscard]] QList<int> columnChoices() const override;
  [[nodiscard]] int columns() const override;

 protected:
  [[nodiscard]] QList<owl::presentation::ui::TileLayout::ViewMode>
  offeredModes() const override;
  void applyMode(owl::presentation::ui::TileLayout::ViewMode mode) override;
  void applyColumns(int columns) override;
};

}  // namespace owl::shell

#endif  // BASES_H

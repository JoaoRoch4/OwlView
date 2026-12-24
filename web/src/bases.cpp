// SPDX-License-Identifier: BSD-3-Clause

#include "bases.h"

#include "doubles.h"

namespace owl::shell {

using owl::presentation::ui::InfoSection;
using owl::presentation::ui::TabEntry;
using owl::presentation::ui::TileLayout;

bool TabsDouble::take(const QString& name, const QJsonValue& value) {
  if (name == QLatin1StringView("entries")) {
    next_ = fromJson<QList<TabEntry>>(value);
    refresh();
    return true;
  }
  if (name == QLatin1StringView("current")) {
    adopt(value.toString());
    return true;
  }
  return Double::take(name, value);
}

void TabsDouble::setCurrent(const QString& key) {
  Tabs::setCurrent(key);
  wrote("current", key);
}

QList<InfoSection> InfoDouble::gather(const QUrl& url) {
  return fromJson<QList<InfoSection>>(ask("gather", {toJson(url)}));
}

ViewsDouble::ViewsDouble(QObject* parent) : ViewModes(parent) {
  connect(parent, SIGNAL(viewChanged()), this, SIGNAL(modeChanged()));
  connect(parent, SIGNAL(columnsChanged()), this, SIGNAL(columnsChanged()));
}

TileLayout::ViewMode ViewsDouble::mode() const {
  return static_cast<TileLayout::ViewMode>(parent()->property("view").toInt());
}

QList<int> ViewsDouble::columnChoices() const { return {0, 1, 2, 3, 4}; }

int ViewsDouble::columns() const {
  return parent()->property("columns").toInt();
}

QList<TileLayout::ViewMode> ViewsDouble::offeredModes() const {
  return {TileLayout::Masonry, TileLayout::Square, TileLayout::Double,
          TileLayout::List};
}

void ViewsDouble::applyMode(TileLayout::ViewMode mode) {
  parent()->setProperty("view", QVariant::fromValue(mode));
}

void ViewsDouble::applyColumns(int columns) {
  parent()->setProperty("columns", columns);
}

}  // namespace owl::shell

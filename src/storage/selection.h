// SPDX-License-Identifier: BSD-3-Clause

#ifndef SELECTION_H
#define SELECTION_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QSet>
#include <QUrl>

namespace owl::storage {

/**
 * The files ticked, by the small square in the left corner of a thumbnail
 * (PickBox.qml; the user, 2026-12-24: "cria um quadradinho no canto esquerdo
 * para operações de arquivos em escala"): what SelectionBar.qml hands
 * FileActions::runMany(). One for the whole app, so what is ticked on the
 * home screen stays ticked through a folder, a search and the file browser.
 */
class Selection : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(int count READ count NOTIFY changed FINAL)
  /** Something is ticked: a tap on a tile ticks it, and opens nothing. */
  Q_PROPERTY(bool active READ active NOTIFY changed FINAL)
  /** In the order they were ticked. */
  Q_PROPERTY(QList<QUrl> sources READ sources NOTIFY changed FINAL)
  /** Another at each change: for has() to be asked again in a binding. */
  Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)

 public:
  using QObject::QObject;

  int count() const { return static_cast<int>(order_.size()); }
  bool active() const { return !order_.isEmpty(); }
  QList<QUrl> sources() const { return order_; }
  int revision() const { return revision_; }

  Q_INVOKABLE bool has(const QUrl& source) const {
    return ticked_.contains(source);
  }
  Q_INVOKABLE void toggle(const QUrl& source);
  /** Every one of sources too ("Select all"); told once. */
  Q_INVOKABLE void add(const QList<QUrl>& sources);
  /** A file that is gone. */
  Q_INVOKABLE void remove(const QUrl& source);
  /** One renamed or moved: ticked still, where it is now. */
  Q_INVOKABLE void move(const QUrl& from, const QUrl& to);
  Q_INVOKABLE void clear();

 signals:
  void changed();

 private:
  void tell();

  QList<QUrl> order_;
  QSet<QUrl> ticked_; /**< order_, to look up: a list asks for each tile. */
  int revision_ = 0;
};

}  // namespace owl::storage

#endif  // SELECTION_H

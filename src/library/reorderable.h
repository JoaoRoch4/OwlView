// SPDX-License-Identifier: BSD-3-Clause

#ifndef REORDERABLE_H
#define REORDERABLE_H

#include <QObject>

namespace owl::library {

/**
 * A list the user puts in order by dragging (a playlist), as a layout sees
 * it: the rows are the layout's (the list as shown, PlaylistSearch's), not
 * the list's. The masonry (MasonryLayout) knows a list only by this, through
 * delegates (the user, 2026-12-16: "Pode ser um delegate de comunicação
 * entre as classes"); a QObject model offers it with Q_INTERFACES, and the
 * layout finds it with qobject_cast.
 */
class Reorderable {
 public:
  Reorderable() = default;
  Reorderable(const Reorderable&) = delete;
  Reorderable& operator=(const Reorderable&) = delete;
  Reorderable(Reorderable&&) = delete;
  Reorderable& operator=(Reorderable&&) = delete;
  virtual ~Reorderable() = default;

  /** Whether a drag may start now: not while a search hides rows. */
  virtual bool canReorder() const = 0;
  /** Moves the row at from to to, both as they are before the move. */
  virtual void move(int from, int to) = 0;
};

}  // namespace owl::library

Q_DECLARE_INTERFACE(owl::library::Reorderable, "owl.library.Reorderable")

#endif  // REORDERABLE_H

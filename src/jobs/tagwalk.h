// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGWALK_H
#define TAGWALK_H

#include <QString>
#include <QStringList>
#include <atomic>

/**
 * @file
 * The tag scan's walk of a folder (Settings → Files, 2026-12-14: "uma
 * analise recursiva"): unlike MediaIndex's, it goes down every level.
 */
namespace owl::jobs::tagwalk {

/**
 * The media files under root (mediaKindOf()), at any depth, by path: not in
 * hidden folders nor in Android/ right under root (apps' own data), never
 * through a link. Stops, with what it found so far, once stop is set.
 * Touches the disk: never on the GUI thread.
 */
QStringList mediaUnder(const QString& root, const std::atomic_bool& stop);

}  // namespace owl::jobs::tagwalk

#endif  // TAGWALK_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef SEEDLISTS_H
#define SEEDLISTS_H

#include <QList>
#include <QString>
#include <functional>

#include "playlistdata.h"
#include "seendata.h"

namespace owl::library {

/**
 * The update that brought the history and the online list (2026-11-15): until
 * then whatever played went into the playlist on show, so today's tabs are the
 * history. Once, they seed both lists; the tabs stay as they are.
 */
struct Seeds {
  QList<SavedSeen> history; /**< Files and links, newest first. */
  QList<SavedSeen> online;  /**< Links only, newest first. */
};

/**
 * Every entry of every tab, each once (sources::keyOf), in the tabs' order,
 * then those noted_at knows (PositionBook's time, s since 1970) put first,
 * the newest on top; the history stops at HistoryList::kLimit.
 */
Seeds seedsFrom(const owl::library::playlist::SavedLibrary& library,
                const std::function<qint64(const QString& key)>& noted_at);

}  // namespace owl::library

#endif  // SEEDLISTS_H

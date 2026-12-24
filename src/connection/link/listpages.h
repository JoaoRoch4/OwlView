// SPDX-License-Identifier: BSD-3-Clause

#ifndef LISTPAGES_H
#define LISTPAGES_H

#include <QString>
#include <QUrl>
#include <expected>

#include "linkanswer.h"

namespace owl::connection::link {

/**
 * The pages of the list page is (isListPage()), by yt-dlp, which only reads
 * the list and none of its videos: a few seconds. It waits for them: off the
 * GUI thread. process_id is the run's, for ytdlp::cancel(). The error is said
 * for the user.
 */
std::expected<LinkList, QString> listPages(const QUrl& page,
                                           const QString& process_id);

}  // namespace owl::connection::link

#endif  // LISTPAGES_H

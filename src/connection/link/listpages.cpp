// SPDX-License-Identifier: BSD-3-Clause

#include "listpages.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QStringList>

#include "applogcalls.h"
#include "ytdlp.h"

namespace owl::connection::link {

namespace {

/** A list stops here: yt-dlp asks YouTube for a hundred at a time. */
constexpr int kMostListed = 500;

}  // namespace

std::expected<LinkList, QString> listPages(const QUrl& page,
                                           const QString& process_id) {
  const QString error = owl::connection::web::ytdlp::prepare({});
  if (!error.isEmpty()) return std::unexpected(error);
  QElapsedTimer clock;
  clock.start();
  const owl::connection::web::ytdlp::Run run = owl::connection::web::ytdlp::run(
      page,
      {QStringLiteral("--flat-playlist"), QStringLiteral("--playlist-end"),
       QString::number(kMostListed), QStringLiteral("--print"),
       QString::fromUtf8(kListPrint), QStringLiteral("--print"),
       QString::fromUtf8(kListItselfPrint)},
      process_id);
  LinkList list = readList(run.out);
  if (list.entries.isEmpty()) {
    return std::unexpected(
        run.error.isEmpty()
            ? QCoreApplication::translate("owl::connection::link::LinkResolver",
                                          "The list has nothing to play.")
            : run.error);
  }
  owl::core::applog::info(owl::core::applog::kWeb,
                          "yt-dlp: a list of {} in {} ms", list.entries.size(),
                          clock.elapsed());
  return list;
}

}  // namespace owl::connection::link

// SPDX-License-Identifier: BSD-3-Clause

#ifndef SEARCHSERVICE_H
#define SEARCHSERVICE_H

#include <QList>
#include <QObject>
#include <QString>
#include <QThreadPool>

#include "searchscore.h"

namespace owl::library::search {

/**
 * The Home's search through the database (MediaDb::candidates(), then
 * ranked()), away from the GUI thread: a search asked while another runs
 * waits for it, and only the newest one's answer comes (a generation
 * number, as owl::media::info::InfoReader's). Its own pool of one thread,
 * not the global one, so the destructor can wait for the search running:
 * it reads the MediaDb, which main() keeps until the engine is gone.
 */
class SearchService : public QObject {
  Q_OBJECT

 public:
  /** At most this many media come back (the search's 500 before). */
  static constexpr int kLimit = 500;

  explicit SearchService(QObject* parent = nullptr);
  ~SearchService() override;
  SearchService(const SearchService&) = delete;
  SearchService& operator=(const SearchService&) = delete;

  /**
   * Looks for text's terms (SearchQuery::forMode: SearchQuery::kLiteral
   * takes the text as one term) among the media of kind ("" for any;
   * "animated" takes GIFs and videos too), those meeting fewer than
   * minTerms of them left out; found() answers, unless another search or
   * cancel() came first. A text of `-` words alone finds nothing but the
   * paths they exclude. Nothing comes without a MediaDb.
   */
  void search(const QString& text, const QString& kind, int minTerms);
  /** The search asked last never answers. */
  void cancel();

 signals:
  /**
   * The newest search's media, in ranked()'s order with no tiebreak, and
   * the paths of the media its `-` terms exclude by a tag.
   */
  void found(const QList<owl::library::search::Scored>& results,
             const QStringList& excluded);

 private:
  /** A search's answer, back on the GUI thread; an old one is dropped. */
  void publish(int generation, const QList<Scored>& results,
               const QStringList& excluded);

  QThreadPool pool_;
  int generation_ = 0; /**< The newest search's; only its answer counts. */
};

}  // namespace owl::library::search

#endif  // SEARCHSERVICE_H

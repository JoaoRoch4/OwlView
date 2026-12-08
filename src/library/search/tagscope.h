// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGSCOPE_H
#define TAGSCOPE_H

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QThreadPool>

#include "posttags.h"
#include "searchquery.h"

namespace owl::library::search {

/**
 * The tags of the media a search bar shows (a drawer's list, the file
 * browser's folders), for its search by tags: read once from the database
 * (MediaDb::tagsOf(), away from the GUI thread, on a pool of its own that
 * the destructor waits for) and kept until the paths change. The search
 * then runs in memory, with no FTS5 (the spec's "As outras barras").
 */
class TagScope : public QObject {
  Q_OBJECT

 public:
  explicit TagScope(QObject* parent = nullptr);
  ~TagScope() override;
  TagScope(const TagScope&) = delete;
  TagScope& operator=(const TagScope&) = delete;

  /**
   * The media to read the tags of, by path; tagsChanged() once they come.
   * The same paths again read nothing.
   */
  void setPaths(const QStringList& paths);
  QStringList paths() const { return paths_; }
  /** Whether the tags of paths() have come. */
  bool ready() const { return ready_; }

  /**
   * Whether query needs the tags: an operator (`-`, `~`, `*`, a namespace)
   * or a word that is a tag here. Otherwise the bar's search stays what it
   * was, the whole text in the name.
   */
  bool wants(const SearchQuery& query) const;
  /**
   * Whether the medium at path, named title, meets minTerms of query's
   * terms or more (pointsOf(): by the title or its tags here) and has none
   * of the tags query excludes. A path with no tags here (a link, a
   * content:// document) goes by its title alone.
   */
  bool matches(const QString& path, const QString& title,
               const SearchQuery& query, int minTerms) const;

 signals:
  /** The tags of paths() came: the search is to be run again. */
  void tagsChanged();
  /** paths() changed (the bar's suggestions count among them). */
  void pathsChanged();

 private:
  using Tags = QHash<QString, QList<owl::library::post::PostTag>>;
  /** An answer, back on the GUI thread; one for older paths is dropped. */
  void publish(int generation, const Tags& tags);

  QThreadPool pool_;
  int generation_ = 0; /**< The newest paths'; only their tags count. */
  QStringList paths_;
  Tags tags_;           /**< By path. */
  QSet<QString> names_; /**< Every tag's name here, lower case. */
  bool ready_ = false;
};

}  // namespace owl::library::search

#endif  // TAGSCOPE_H

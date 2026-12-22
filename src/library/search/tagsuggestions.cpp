// SPDX-License-Identifier: BSD-3-Clause

#include "tagsuggestions.h"

#include <owl/external/qt/async/thread.h>

#include <QHash>
#include <QMetaObject>
#include <algorithm>
#include <utility>

#include "mediadb.h"
#include "searchquery.h"

namespace owl::library::search {

namespace {

/**
 * Every tag of the media at paths, each with how many of them have it, the
 * most used first (then by name).
 */
QList<TagHint> tagsAmong(const owl::library::database::MediaDb& db,
                         const QStringList& paths) {
  QHash<QPair<QString, QString>, int> counts;  // (ns, name) → uses.
  const QHash<QString, QList<owl::library::post::PostTag>> tags =
      db.tagsOf(paths);
  for (const QList<owl::library::post::PostTag>& ones : tags) {
    for (const owl::library::post::PostTag& tag : ones) {
      ++counts[{tag.ns, tag.name}];
    }
  }
  QList<TagHint> all;
  all.reserve(counts.size());
  for (auto count = counts.cbegin(); count != counts.cend(); ++count) {
    all.append({count.key().second, count.key().first, count.value()});
  }
  std::ranges::sort(all, [](const TagHint& a, const TagHint& b) {
    return a.uses != b.uses ? a.uses > b.uses : a.name < b.name;
  });
  return all;
}

/** The first kMaxHints of tags (already in order) whose name starts so. */
QList<TagHint> startingWith(const QList<TagHint>& tags, const QString& word) {
  QList<TagHint> found;
  for (const TagHint& tag : tags) {
    if (found.size() >= TagSuggestions::kMaxHints) break;
    if (tag.name.startsWith(word, Qt::CaseInsensitive)) found.append(tag);
  }
  return found;
}

}  // namespace

TagSuggestions::TagSuggestions(QObject* parent) : QObject(parent) {
  delay_.setSingleShot(true);
  delay_.setInterval(kDelayMs);
  connect(&delay_, &QTimer::timeout, this, &TagSuggestions::ask);
  // One read at a time; those still waiting are dropped by a newer one.
  pool_.setMaxThreadCount(1);
}

TagSuggestions::~TagSuggestions() {
  pool_.clear();
  pool_.waitForDone();
}

void TagSuggestions::setText(const QString& text) {
  if (text == text_) return;
  text_ = text;
  emit textChanged();
  // Whatever was asked is for another word now.
  ++generation_;
  pool_.clear();
  if (typedWord(text_).word.size() < kMinLetters) {
    delay_.stop();
    setHints({});
    return;
  }
  // The old hints stay until the new ones come: no blink at each letter.
  delay_.start();
}

void TagSuggestions::setScope(const QStringList& scope) {
  if (scope == scope_) return;
  scope_ = scope;
  ++scope_generation_;
  scope_tags_.reset();
  emit scopeChanged();
  askAgain();
}

void TagSuggestions::setScoped(bool scoped) {
  if (scoped == scoped_) return;
  scoped_ = scoped;
  emit scopeChanged();
  askAgain();
}

void TagSuggestions::askAgain() {
  if (typedWord(text_).word.size() >= kMinLetters) {
    ++generation_;
    pool_.clear();
    delay_.start();
  }
}

QString TagSuggestions::pick(int index) const {
  if (index < 0 || index >= hints_.size()) return text_;
  return replaceTypedWord(text_, hints_.at(index).name);
}

void TagSuggestions::ask() {
  const owl::library::database::MediaDb* db =
      owl::library::database::MediaDb::instance();
  if (!db) return;
  // A list with no media of its own has no tags to suggest.
  if (scoped_ && scope_.isEmpty()) {
    setHints({});
    return;
  }
  const QString word = typedWord(text_).word.toLower();
  owl::external::qt::async::start(
      pool_, "tag suggestions",
      [this, db, word, scope = scope_, scope_tags = scope_tags_,
       generation = generation_,
       scope_generation = scope_generation_]() mutable {
        QList<TagHint> hints;
        if (scope.isEmpty()) {
          for (const owl::library::database::MediaDb::TagUse& tag :
               db->suggestions(word, kMaxHints)) {
            hints.append({tag.name, tag.ns, tag.uses});
          }
        } else {
          // Read once per scope; the next words look in what was kept.
          if (!scope_tags) {
            scope_tags =
                std::make_shared<const QList<TagHint>>(tagsAmong(*db, scope));
          }
          hints = startingWith(*scope_tags, word);
        }
        // Back to the GUI thread; dropped there if this object is gone (the
        // destructor waits for this function, not for the event posted).
        QMetaObject::invokeMethod(
            this,
            [this, generation, scope_generation, hints = std::move(hints),
             scope_tags = std::move(scope_tags)] {
              publish(generation, scope_generation, hints, scope_tags);
            },
            Qt::QueuedConnection);
      });
}

void TagSuggestions::publish(int generation, int scope_generation,
                             const QList<TagHint>& hints,
                             const ScopeTags& scope_tags) {
  // The scope's tags hold however old the word is, while it is the scope.
  if (scope_generation == scope_generation_ && scope_tags) {
    scope_tags_ = scope_tags;
  }
  if (generation != generation_) return;
  setHints(hints);
}

void TagSuggestions::setHints(const QList<TagHint>& hints) {
  if (hints == hints_) return;
  hints_ = hints;
  emit hintsChanged();
}

}  // namespace owl::library::search

#include "moc_tagsuggestions.cpp"  // IWYU pragma: keep

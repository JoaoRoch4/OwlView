// SPDX-License-Identifier: BSD-3-Clause

#ifndef LINKKINDS_H
#define LINKKINDS_H

#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>
#include <functional>

#include "statefile.h"

namespace owl::connection::link {

/**
 * What the app knows of a link before resolving it, and learns after (the
 * user's request of 2026-11-16): a direct file, which the player opens at once
 * without yt-dlp (rule34's, rule34video's get_file); a page, which yt-dlp
 * extracts; or a YouTube page whose JS challenge must be solved, which then
 * skips the attempt without it. Learnt per site and first folder of the path
 * (keyOf), kept in links.json in the app's cache (StateFile): the next link
 * of a site takes the fast way at once, and losing the file costs one slow
 * resolve.
 */
class LinkKinds : public QObject {
  Q_OBJECT

 public:
  enum class Kind { kDirect, kPage, kChallenge };
  Q_ENUM(Kind)
  /**
   * How long a learnt challenge holds: YouTube changes its rules, so after a
   * day the attempt without it is tried again.
   */
  static constexpr qint64 kChallengeLifeS = qint64{24} * 60 * 60;

  explicit LinkKinds(QObject* parent = nullptr);
  ~LinkKinds() override;

  /**
   * A link that names a media file (linkFileName) is direct; else what was
   * learnt for its key; else a page.
   */
  Kind kindOf(const QUrl& link) const;

  /**
   * yt-dlp found a file at link itself (its generic extractor's "direct"):
   * the next links of its key play straight.
   */
  void learnDirect(const QUrl& link);
  /**
   * YouTube refused link without the challenge (yt-dlp's error, or the
   * player's on the file it got): the next links start with it solved.
   */
  void learnChallenge(const QUrl& link);
  /**
   * What was learnt for link's key is wrong (the player couldn't open a
   * "direct" link, or YouTube took one without the challenge): forgotten.
   */
  void forget(const QUrl& link);

  /**
   * The site, in lower case, and the first folder of the path:
   * "rule34video.com/get_file" apart from "rule34video.com/videos". YouTube
   * is one key ("youtube"), its rules being the same for every video.
   */
  static QString keyOf(const QUrl& link);

  /**
   * The time learning stamps, in s since 1970 (the system clock by default).
   */
  void setClockForTesting(std::function<qint64()> now);

 private:
  struct Learnt {
    Kind kind = Kind::kPage;
    qint64 at = 0;
  };

  void learn(const QUrl& link, Kind kind);

  QHash<QString, Learnt> learnt_;
  std::function<qint64()> now_;
  /** After learnt_: its destructor writes a last snapshot of it. */
  owl::core::StateFile file_;
};

}  // namespace owl::connection::link

#endif  // LINKKINDS_H

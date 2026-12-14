// SPDX-License-Identifier: BSD-3-Clause

#ifndef POSTNAME_H
#define POSTNAME_H

#include <QString>
#include <QStringView>

namespace owl::library::post {

/**
 * What a file's name says of its rule34 post (the user's request of
 * 2026-12-14: "Na busca por tags tente achar mais metodos de encontrar a
 * origem do post tipo id e md5 no proprio titulo"). The name is the title
 * the app shows, so it is the title's id and md5 too.
 */
struct NamedPost {
  QString id;  /**< The post's number; empty when the name has none. */
  QString md5; /**< The site's md5 of the file, lowercase; empty when none. */
  /**
   * The id is the name's digits alone (`1234567.mp4`), which any app could
   * have written: the post counts only when its md5 is the file's
   * (isPostFile()).
   */
  bool weak = false;

  bool operator==(const NamedPost&) const = default;
};

/**
 * The rule34 post a file's name names. The id comes from rule34's name
 * next to a number (gallery-dl's `rule34_<id>_<md5>`, the script's
 * `rule34_<id>` and its `rule34 <id>` title, `rule34.xxx - <id>`,
 * `Rule 34 #<id>`, `r34-<id>`, `rule34_post_<id>`) or from a post's link
 * kept as a name (`id=<id>` with rule34 in it); the md5 from 32 hex digits
 * on their own (the site's `<md5>.jpeg`, `sample_<md5>`, `thumbnail_<md5>`,
 * yt-dlp's `[<md5>]`). Other sites' names (`gelbooru_<id>`, `rule34video`,
 * `rule34.paheal`) give no id: their numbers are other posts. A name of
 * 5 to 9 digits alone gives a weak id. Empty when the name names nothing.
 */
NamedPost postNamed(QStringView name);

/**
 * Whether the file at path is the one whose md5 is md5: its md5 is worked
 * out here and never sent anywhere (the user's photos aren't the site's
 * business). False when md5 is empty or the file can't be read.
 */
bool isPostFile(const QString& path, const QString& md5);

}  // namespace owl::library::post

#endif  // POSTNAME_H

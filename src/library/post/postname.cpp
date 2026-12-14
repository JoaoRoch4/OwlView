// SPDX-License-Identifier: BSD-3-Clause

#include "postname.h"

#include <QCryptographicHash>
#include <QFile>
#include <QRegularExpression>
#include <QRegularExpressionMatch>

namespace owl::library::post {

namespace {

/**
 * rule34's name as people write it (rule34, Rule 34, rule-34, r34,
 * rule34.xxx), on its own: not a piece of a longer word (car34,
 * rule34video), and with no other domain after it (rule34.paheal, another
 * site), but a dot and a number (rule34.1234567) still count.
 */
constexpr char kRule34Pattern[] =
    "(?<![0-9a-z])(?:rule[ _-]?34|r34)"
    "(?:\\.xxx(?![0-9a-z])|(?=\\.[0-9])|(?![.0-9a-z]))";

/** rule34's name anywhere in a name. */
const QRegularExpression& rule34Name() {
  static const QRegularExpression kRule34Name(
      QLatin1StringView(kRule34Pattern),
      QRegularExpression::CaseInsensitiveOption);
  return kRule34Name;
}

/**
 * rule34's name, then a number: what separates them (spaces, _ . # = : -)
 * and, maybe, the word post or id. The number ends the word, so the digits
 * an md5 starts with (rule34_12ab…) are no id.
 */
const QRegularExpression& rule34Number() {
  static const QRegularExpression kRule34Number(
      QLatin1StringView(kRule34Pattern) +
          QStringLiteral("[\\s_.#=:-]*(?:(?:post|id)[\\s_.#=:-]*)?"
                         "([0-9]{1,9})(?![0-9a-z])"),
      QRegularExpression::CaseInsensitiveOption);
  return kRule34Number;
}

/** A post's link kept as a name: its id=, read only beside rule34's name. */
const QRegularExpression& linkId() {
  static const QRegularExpression kLinkId(
      QStringLiteral("(?<![0-9a-z])id=([0-9]{1,9})(?![0-9a-z])"),
      QRegularExpression::CaseInsensitiveOption);
  return kLinkId;
}

/** 32 hex digits on their own: 64 of them are a SHA-256, no md5. */
const QRegularExpression& md5Digits() {
  static const QRegularExpression kMd5Digits(
      QStringLiteral("(?<![0-9a-f])([0-9a-f]{32})(?![0-9a-f])"),
      QRegularExpression::CaseInsensitiveOption);
  return kMd5Digits;
}

/**
 * The digits alone, maybe with the copy's " (1)" Android adds: 5 to 9 of
 * them (rule34's ids; fewer are too common a name, more are a time).
 */
const QRegularExpression& digitsAlone() {
  static const QRegularExpression kDigitsAlone(
      QStringLiteral("^([0-9]{5,9})(?:\\s*\\([0-9]+\\))?$"));
  return kDigitsAlone;
}

/** The name without its extension (1234567 of 1234567.mp4). */
QStringView stemOf(QStringView name) {
  const qsizetype dot = name.lastIndexOf(u'.');
  return dot > 0 ? name.first(dot) : name;
}

}  // namespace

NamedPost postNamed(QStringView name) {
  NamedPost named;
  if (const QRegularExpressionMatch md5 = md5Digits().matchView(name);
      md5.hasMatch()) {
    named.md5 = md5.captured(1).toLower();
  }
  if (const QRegularExpressionMatch number = rule34Number().matchView(name);
      number.hasMatch()) {
    named.id = number.captured(1);
    return named;
  }
  if (rule34Name().matchView(name).hasMatch()) {
    if (const QRegularExpressionMatch link = linkId().matchView(name);
        link.hasMatch()) {
      named.id = link.captured(1);
      return named;
    }
  }
  if (named.md5.isEmpty()) {
    if (const QRegularExpressionMatch digits =
            digitsAlone().matchView(stemOf(name));
        digits.hasMatch()) {
      named.id = digits.captured(1);
      named.weak = true;
    }
  }
  return named;
}

bool isPostFile(const QString& path, const QString& md5) {
  if (md5.isEmpty()) return false;
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return false;
  QCryptographicHash hash(QCryptographicHash::Md5);
  if (!hash.addData(&file)) return false;
  return QString::fromLatin1(hash.result().toHex()) == md5.toLower();
}

}  // namespace owl::library::post

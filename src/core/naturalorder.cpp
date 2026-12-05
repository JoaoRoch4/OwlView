// SPDX-License-Identifier: BSD-3-Clause

#include "naturalorder.h"

#include <QChar>

namespace owl::core {

namespace {

bool isDigit(QChar c) { return c >= u'0' && c <= u'9'; }

/** Where the run of digits starting at from ends. */
qsizetype digitsEnd(QStringView text, qsizetype from) {
  while (from < text.size() && isDigit(text[from])) ++from;
  return from;
}

/**
 * Where the run [from, end) starts once its leading zeros are skipped (its
 * last digit stays: "000" is 0).
 */
qsizetype numberStart(QStringView text, qsizetype from, qsizetype end) {
  while (from + 1 < end && text[from] == u'0') ++from;
  return from;
}

int sign(bool less) { return less ? -1 : 1; }

}  // namespace

int naturalCompare(QStringView a, QStringView b) {
  qsizetype i = 0;
  qsizetype j = 0;
  // The first difference of case or of leading zeros: the order of names
  // that are otherwise the same.
  int tie = 0;
  while (i < a.size() && j < b.size()) {
    if (isDigit(a[i]) && isDigit(b[j])) {
      const qsizetype a_end = digitsEnd(a, i);
      const qsizetype b_end = digitsEnd(b, j);
      const qsizetype a_start = numberStart(a, i, a_end);
      const qsizetype b_start = numberStart(b, j, b_end);
      // More digits, a bigger number; as many, the first digit that differs.
      if (a_end - a_start != b_end - b_start) {
        return sign(a_end - a_start < b_end - b_start);
      }
      for (qsizetype k = 0; k < a_end - a_start; ++k) {
        if (a[a_start + k] != b[b_start + k]) {
          return sign(a[a_start + k] < b[b_start + k]);
        }
      }
      // The same number: fewer leading zeros first.
      if (tie == 0 && a_start - i != b_start - j) {
        tie = sign(a_start - i < b_start - j);
      }
      i = a_end;
      j = b_end;
      continue;
    }
    const QChar folded_a = a[i].toCaseFolded();
    const QChar folded_b = b[j].toCaseFolded();
    if (folded_a != folded_b) return sign(folded_a < folded_b);
    if (tie == 0 && a[i] != b[j]) tie = sign(a[i] < b[j]);
    ++i;
    ++j;
  }
  // One is the other's start: the shorter first.
  if (i < a.size()) return 1;
  if (j < b.size()) return -1;
  return tie;
}

}  // namespace owl::core

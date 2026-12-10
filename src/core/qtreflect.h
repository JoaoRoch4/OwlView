// SPDX-License-Identifier: BSD-3-Clause

#ifndef QTREFLECT_H
#define QTREFLECT_H

#include <QString>
#include <rfl.hpp>
#include <string>

/**
 * QString for reflect-cpp, as UTF-8 text: a struct with QString fields is
 * read and written by rfl::json as it is, without a twin made of
 * std::string for the file (the tags' cache, tagentry.h). Included before
 * any rfl call on such a struct, in the file that makes it.
 */
template <>
struct rfl::Reflector<QString> {
  using ReflType = std::string;
  static QString to(const ReflType& text) {
    return QString::fromStdString(text);
  }
  static ReflType from(const QString& text) { return text.toStdString(); }
};

#endif  // QTREFLECT_H

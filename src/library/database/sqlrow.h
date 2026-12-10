// SPDX-License-Identifier: BSD-3-Clause

#ifndef SQLROW_H
#define SQLROW_H

#include <sqlite3.h>

#include <QByteArray>
#include <QLatin1String>
#include <QString>
#include <QtGlobal>
#include <cstddef>
#include <rfl.hpp>
#include <type_traits>
#include <utility>

/**
 * A query's row as a struct (the user's request of 2026-12-10): SQLite
 * answers the query, as everywhere in MediaDb, and reflect-cpp builds the
 * struct from the row. The row's columns are the struct's fields, in
 * order and by name (an `AS` renames a column): columnsOf() writes that
 * list from rfl::fields(), and a debug build checks each name. Each
 * column is read by its field's type, chosen at compile time: no JSON, no
 * QVariant in between.
 */
namespace owl::library::database::sqlrow {

/** T's fields' names as a SELECT's list: "name, ns, uses". */
template <typename T>
QString columnsOf() {
  QString list;
  for (const auto& field : rfl::fields<T>()) {
    if (!list.isEmpty()) list += QLatin1String(", ");
    list += QString::fromStdString(field.name());
  }
  return list;
}

template <typename>
inline constexpr bool kAlwaysFalse = false;

/** Column i of row as a field of type V. */
template <typename V>
V columnAs(sqlite3_stmt* row, int i) {
  if constexpr (std::is_same_v<V, QString>) {
    // UTF-8 text: sqlite3_column_blob gives its bytes as void*, which
    // converts without a reinterpret_cast.
    const void* bytes = sqlite3_column_blob(row, i);
    return QString::fromUtf8(static_cast<const char*>(bytes),
                             sqlite3_column_bytes(row, i));
  } else if constexpr (std::is_same_v<V, bool>) {
    return sqlite3_column_int64(row, i) != 0;
  } else if constexpr (std::is_integral_v<V>) {
    return static_cast<V>(sqlite3_column_int64(row, i));
  } else if constexpr (std::is_floating_point_v<V>) {
    return static_cast<V>(sqlite3_column_double(row, i));
  } else {
    static_assert(kAlwaysFalse<V>, "sqlrow: a field SQLite has no column for");
  }
}

/** Whether row's columns are T's fields, by name and count. */
template <typename T>
bool namesMatch(sqlite3_stmt* row) {
  const auto fields = rfl::fields<T>();
  if (sqlite3_column_count(row) != static_cast<int>(fields.size())) {
    return false;
  }
  for (std::size_t i = 0; i < fields.size(); ++i) {
    const char* name = sqlite3_column_name(row, static_cast<int>(i));
    if (name == nullptr || fields[i].name() != name) return false;
  }
  return true;
}

/**
 * The row sqlite3_step() is on, as a T. Its columns are T's fields in
 * order (columnsOf<T>(), or an `AS` for each one whose name differs).
 */
template <typename T>
T rowAs(sqlite3_stmt* row) {
  Q_ASSERT_X(namesMatch<T>(row), "sqlrow::rowAs",
             "the query's columns are not the struct's fields");
  using Tuple = rfl::named_tuple_t<T>;
  using Fields = typename Tuple::Fields;
  return rfl::from_named_tuple<T>(
      [row]<std::size_t... I>(std::index_sequence<I...>) {
        return Tuple(rfl::Tuple<rfl::tuple_element_t<I, Fields>...>(
            rfl::tuple_element_t<I, Fields>(
                columnAs<typename rfl::tuple_element_t<I, Fields>::Type>(
                    row, static_cast<int>(I)))...));
      }(std::make_index_sequence<Tuple::size()>{}));
}

}  // namespace owl::library::database::sqlrow

#endif  // SQLROW_H

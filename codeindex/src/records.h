// SPDX-License-Identifier: BSD-3-Clause

#ifndef CODEINDEX_RECORDS_H
#define CODEINDEX_RECORDS_H

#include <cstdint>
#include <string>

namespace codeindex {

/**
 * One file the index read: a source, a header or a metatypes JSON. The
 * `hash` (XXH3-128, hex) says whether it changed since; `parse_ms` is how
 * long its unit took, which orders the next run's queue.
 */
struct FileRow {
  std::string path;            /**< Relative to the repository, `src/x.cpp`. */
  std::string hash;            /**< XXH3-128 of the contents, 32 hex digits. */
  std::string kind;            /**< `source`, `header` or `metatypes`. */
  std::int64_t parse_ms = 0;   /**< The unit's parse time, 0 for a header. */
  std::int64_t indexed_at = 0; /**< Unix seconds of the run that read it. */
};

/** A header that a unit includes, directly or not, under `src/`. */
struct IncludeRow {
  std::string tu;     /**< The unit, `src/x.cpp`. */
  std::string header; /**< The header, `src/x.h`. */
};

/**
 * One declaration, by its USR, at its canonical declaration. Its definition,
 * when it is elsewhere, is a DefinitionRow.
 */
struct SymbolRow {
  std::string usr;
  /** One of `namespace class struct union enum enumerator function method
   * constructor destructor field variable alias`. */
  std::string kind;
  std::string name;
  std::string qualified;  /**< `ns::Class::name`. */
  std::string signature;  /**< The declaration as written, without a body. */
  std::string access;     /**< `public`, `protected`, `private` or empty. */
  std::string parent_usr; /**< The enclosing class or namespace, or empty. */
  std::string file;
  int line = 0;
  bool is_static = false;
  bool is_virtual = false;
  bool is_const = false;
  bool is_override = false;
  std::string brief; /**< The doc comment's first sentence. */
  std::string doc;   /**< The whole doc comment, without its markers. */
};

/** Where a symbol is defined, when that is not its declaration. */
struct DefinitionRow {
  std::string usr;
  std::string file;
  int line = 0;
};

/**
 * An edge between two symbols, kept in the file where it is written. The
 * target outside `src/` (`QObject`) has only its name.
 */
struct RelationRow {
  std::string from_usr;
  std::string to_usr;
  std::string to_name; /**< The target's qualified name, always filled. */
  std::string kind;    /**< `base`, `override` or `calls`. */
  std::string file;
  int line = 0;
};

/** A class that moc saw, with its QML name when it has one. */
struct QtTypeRow {
  std::string qualified;
  std::string qml_name;
  std::string file;
  int line = 0;
};

/** A property, signal, slot or invokable of a QtTypeRow. */
struct QtMemberRow {
  std::string owner; /**< The class's qualified name. */
  std::string kind;  /**< `property`, `signal`, `slot` or `invokable`. */
  std::string name;
  std::string type;
  std::string read;
  std::string write;
  std::string notify;
  std::string file;
  int line = 0;
  bool constant = false;
  bool is_final = false;
};

}  // namespace codeindex

#endif  // CODEINDEX_RECORDS_H

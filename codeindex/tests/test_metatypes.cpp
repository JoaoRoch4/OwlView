// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "metatypes.h"

namespace {

namespace fs = std::filesystem;
using codeindex::QtMemberRow;
using codeindex::QtRows;
using codeindex::QtTypeRow;

const fs::path kRoot = CODEINDEX_FIXTURES;
/** The YAML fixtures as JSON, written by the build (tojson.py). */
const fs::path kJson = CODEINDEX_JSON_FIXTURES;

/** The fixture's three entries, read once for the whole file. */
const QtRows& rows() {
  static const QtRows read =
      codeindex::readMetatypes(kJson / "metatypes.json", kRoot);
  return read;
}

const QtTypeRow& type(const std::string& qualified) {
  const auto& types = rows().types;
  const auto found = std::ranges::find(types, qualified, &QtTypeRow::qualified);
  REQUIRE(found != types.end());
  return *found;
}

const QtMemberRow& member(const std::string& owner, const std::string& kind,
                          const std::string& name) {
  const auto& members = rows().members;
  const auto found = std::ranges::find_if(members, [&](const QtMemberRow& row) {
    return row.owner == owner && row.kind == kind && row.name == name;
  });
  REQUIRE(found != members.end());
  return *found;
}

TEST_CASE("types and qml names", "[metatypes]") {
  REQUIRE(rows().types.size() == 3);
  CHECK(std::ranges::count_if(rows().types, [](const QtTypeRow& row) {
          return !row.qml_name.empty();
        }) == 2);
  CHECK(type("Lamp").qml_name == "Lamp");  // QML.Element: auto
  CHECK(type("HomeItem").qml_name == "homeItem");
  CHECK(type("util::Helper").qml_name.empty());
}

TEST_CASE("type files and lines", "[metatypes]") {
  CHECK(type("Lamp").file == "src/lamp.h");
  CHECK(type("Lamp").line == 7);
  // moc names homeitems.h alone; it lives one folder below src/.
  CHECK(type("HomeItem").file == "src/home/homeitems.h");
  CHECK(type("util::Helper").file.empty());  // An entry with no inputFile.
}

TEST_CASE("members", "[metatypes]") {
  const auto& level = member("Lamp", "property", "level");
  CHECK(level.type == "int");
  CHECK(level.read == "level");
  CHECK(level.write.empty());
  CHECK(level.notify == "levelChanged");
  CHECK(level.is_final);
  CHECK_FALSE(level.constant);
  CHECK(level.file == "src/lamp.h");
  CHECK(level.line == 9);

  const auto& changed = member("Lamp", "signal", "levelChanged()");
  CHECK(changed.type == "void");
  CHECK(changed.line == 18);
  CHECK(member("Lamp", "invokable", "glow(int ms)").type == "void");
  CHECK(member("util::Helper", "slot", "reset()").file.empty());

  CHECK(member("HomeItem", "property", "source").type == "QUrl");
  CHECK(member("HomeItem", "property", "name").type == "QString");
  CHECK(std::ranges::count(rows().members, std::string("HomeItem"),
                           &QtMemberRow::owner) == 2);
}

TEST_CASE("a file that is not moc's JSON is an error", "[metatypes]") {
  CHECK_THROWS_AS(codeindex::readMetatypes(kRoot / "absent.json", kRoot),
                  std::runtime_error);
  CHECK_THROWS_AS(codeindex::readMetatypes(kRoot / "qt.h", kRoot),
                  std::runtime_error);
}

}  // namespace

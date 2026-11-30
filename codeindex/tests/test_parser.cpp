// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <string>
#include <vector>

#include "parser.h"

namespace {

namespace fs = std::filesystem;
using codeindex::Batch;
using codeindex::RelationRow;
using codeindex::SymbolRow;

const fs::path kRoot = CODEINDEX_FIXTURES;

bool always(const std::string& /*file*/) { return true; }

codeindex::Unit unitOf(const std::string& file) {
  return {.file = file,
          .absolute = kRoot / file,
          .args = {"clang++", "-std=c++23", "-I" + kRoot.string(),
                   "-resource-dir=" CODEINDEX_RESOURCE_DIR, "-fsyntax-only",
                   (kRoot / file).string()}};
}

/** `src/lamp.cpp`, every file emitted, parsed once for the whole file. */
const Batch& lamp() {
  static const Batch batch =
      codeindex::parseUnit(unitOf("src/lamp.cpp"), kRoot, always);
  return batch;
}

std::vector<SymbolRow> named(const Batch& batch, const std::string& qualified) {
  std::vector<SymbolRow> found;
  std::ranges::copy_if(
      batch.symbols, std::back_inserter(found),
      [&](const SymbolRow& row) { return row.qualified == qualified; });
  return found;
}

SymbolRow only(const Batch& batch, const std::string& qualified) {
  const auto found = named(batch, qualified);
  INFO(qualified);
  REQUIRE(found.size() == 1);
  return found.front();
}

SymbolRow overload(const Batch& batch, const std::string& signature) {
  for (const auto& row : batch.symbols) {
    if (row.signature == signature) {
      return row;
    }
  }
  FAIL("no symbol with the signature " << signature);
  return {};
}

std::vector<RelationRow> relations(const Batch& batch, const std::string& kind,
                                   const std::string& from) {
  std::vector<RelationRow> found;
  std::ranges::copy_if(batch.relations, std::back_inserter(found),
                       [&](const RelationRow& row) {
                         return row.kind == kind && row.from_usr == from;
                       });
  return found;
}

}  // namespace

TEST_CASE("the fixture parses", "[parser]") {
  REQUIRE(lamp().tu == "src/lamp.cpp");
  REQUIRE(lamp().errors.empty());
  REQUIRE(lamp().parse_ms >= 0);
}

TEST_CASE("two overloads, two USRs", "[parser]") {
  const auto glows = named(lamp(), "Lamp::glow");
  REQUIRE(glows.size() == 2);
  REQUIRE(glows[0].usr != glows[1].usr);
  const auto one = overload(lamp(), "void glow(int ms)");
  const auto two = overload(lamp(), "void glow(int ms, int times)");
  REQUIRE(one.qualified == "Lamp::glow");
  REQUIRE(two.qualified == "Lamp::glow");
}

TEST_CASE("signatures, kinds and owners", "[parser]") {
  const auto lampClass = only(lamp(), "Lamp");
  REQUIRE(lampClass.kind == "class");
  REQUIRE(lampClass.signature == "class Lamp : public QObject");
  REQUIRE(lampClass.parent_usr.empty());

  const auto glow = overload(lamp(), "void glow(int ms)");
  REQUIRE(glow.kind == "method");
  REQUIRE(glow.access == "public");
  REQUIRE(glow.parent_usr == lampClass.usr);
  REQUIRE(glow.file == "src/lamp.h");
  REQUIRE(glow.line == 12);

  const auto event = only(lamp(), "Lamp::event");
  REQUIRE(event.signature == "bool event(int e)");
  REQUIRE(event.is_virtual);
  REQUIRE(event.is_override);

  const auto level = only(lamp(), "Lamp::level_");
  REQUIRE(level.kind == "field");
  REQUIRE(level.access == "private");
  REQUIRE(level.signature == "int level_");
}

TEST_CASE("doc and brief", "[parser]") {
  const auto lampClass = only(lamp(), "Lamp");
  REQUIRE(lampClass.brief == "The light.");
  REQUIRE(lampClass.doc.contains("`lamp/<id>.json`"));
  REQUIRE(only(lamp(), "Lamp::level_").brief == "The level, 0 to 100.");
  REQUIRE(overload(lamp(), "void glow(int ms, int times)").brief ==
          "Glows `times` times.");
}

TEST_CASE("relations", "[parser]") {
  const auto lampClass = only(lamp(), "Lamp");
  const auto bases = relations(lamp(), "base", lampClass.usr);
  REQUIRE(bases.size() == 1);
  REQUIRE(bases[0].to_name == "QObject");
  REQUIRE(bases[0].to_usr.empty());
  REQUIRE(bases[0].file == "src/lamp.h");

  const auto event = only(lamp(), "Lamp::event");
  const auto overrides = relations(lamp(), "override", event.usr);
  REQUIRE(overrides.size() == 1);
  REQUIRE(overrides[0].to_name == "QObject::event");

  const auto one = overload(lamp(), "void glow(int ms)");
  const auto two = overload(lamp(), "void glow(int ms, int times)");
  const auto fromTwo = relations(lamp(), "calls", two.usr);
  REQUIRE(fromTwo.size() == 1);  // The lambda's own call operator is no symbol.
  REQUIRE(fromTwo[0].to_usr == one.usr);
  REQUIRE(fromTwo[0].to_name == "Lamp::glow");
  REQUIRE(fromTwo[0].file == "src/lamp.cpp");
  REQUIRE(fromTwo[0].line == 6);

  const auto fromEvent = relations(lamp(), "calls", event.usr);
  REQUIRE(fromEvent.size() == 1);
  REQUIRE(fromEvent[0].to_usr == one.usr);
  REQUIRE(fromEvent[0].line == 13);
}

TEST_CASE("macro members are not symbols", "[parser]") {
  for (const auto& row : lamp().symbols) {
    INFO(row.qualified);
    REQUIRE(row.name != "staticMetaObject");
    REQUIRE(row.name != "qt_metacall");
  }
}

TEST_CASE("parameters and locals are not symbols", "[parser]") {
  for (const auto& row : lamp().symbols) {
    INFO(row.qualified);
    for (const auto* local : {"ms", "times", "e", "once", "i"}) {
      REQUIRE(row.name != local);
    }
  }
}

TEST_CASE("definitions", "[parser]") {
  for (const auto* signature :
       {"void glow(int ms)", "void glow(int ms, int times)"}) {
    const auto glow = overload(lamp(), signature);
    REQUIRE(glow.file == "src/lamp.h");
    const auto defined =
        std::ranges::count_if(lamp().definitions, [&](const auto& row) {
          return row.usr == glow.usr && row.file == "src/lamp.cpp";
        });
    REQUIRE(defined == 1);
  }
}

TEST_CASE("includes", "[parser]") {
  REQUIRE(lamp().includes == std::vector<std::string>{"src/lamp.h"});
}

TEST_CASE("emit filter", "[parser]") {
  const auto batch = codeindex::parseUnit(
      unitOf("src/lamp.cpp"), kRoot,
      [](const std::string& file) { return file == "src/lamp.cpp"; });
  for (const auto& row : batch.symbols) {
    REQUIRE(row.file != "src/lamp.h");
  }
  REQUIRE(std::ranges::count(batch.relations, std::string("calls"),
                             &RelationRow::kind) == 2);
  REQUIRE(std::ranges::count(batch.relations, std::string("base"),
                             &RelationRow::kind) == 0);
  REQUIRE(batch.definitions.size() == 3);  // Both glows and event.
}

TEST_CASE("a forward declaration does not move a class", "[parser]") {
  const auto batch =
      codeindex::parseUnit(unitOf("src/fwduse.cpp"), kRoot, always);
  REQUIRE(batch.errors.empty());
  const auto lampClass = only(batch, "Lamp");
  REQUIRE(lampClass.file == "src/lamp.h");
  REQUIRE(lampClass.brief == "The light.");
  REQUIRE(lampClass.signature.contains(": public QObject"));
  REQUIRE(batch.includes ==
          std::vector<std::string>{"src/fwd.h", "src/lamp.h"});
  REQUIRE(only(batch, "hold").file == "src/fwd.h");
}

TEST_CASE("first sentence", "[parser]") {
  REQUIRE(codeindex::firstSentence("The light. Kept in x.") == "The light.");
  REQUIRE(codeindex::firstSentence("Reads `a.b` fast. More.") ==
          "Reads `a.b` fast.");
  REQUIRE(codeindex::firstSentence("Reads the\n  thing. More.") ==
          "Reads the thing.");
  REQUIRE(codeindex::firstSentence("No end") == "No end");
  REQUIRE(codeindex::firstSentence("Stops? Yes.") == "Stops?");
}

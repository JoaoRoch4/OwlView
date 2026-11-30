// SPDX-License-Identifier: BSD-3-Clause

// Prints the adjusted command line of one unit, without the compiler, each
// argument ended by a NUL, to check by hand that a real unit parses:
//   codeindex_print_args <compile_commands.json> <root> src/x.cpp |
//     xargs -0 ~/llvm-22/bin/clang++

#include <cstdio>
#include <print>
#include <span>
#include <string_view>

#include "compiledb.h"

int main(int argc, char** argv) {
  const std::span args(argv, static_cast<std::size_t>(argc));
  if (args.size() != 4) {
    std::println(stderr,
                 "usage: codeindex_print_args <compile_commands.json> <root> "
                 "<src/file.cpp>");
    return 2;
  }
  for (const auto& unit : codeindex::loadUnits(args[1], args[2])) {
    if (unit.file != std::string_view(args[3])) {
      continue;
    }
    const auto adjusted = codeindex::adjustArgs(unit.args);
    for (const auto& arg : std::span(adjusted).subspan(1)) {
      std::fwrite(arg.data(), 1, arg.size(), stdout);
      std::fputc('\0', stdout);
    }
    return 0;
  }
  std::println(stderr, "{}: no such unit", args[3]);
  return 1;
}

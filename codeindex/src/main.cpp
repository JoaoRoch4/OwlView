// SPDX-License-Identifier: BSD-3-Clause

#include <CLI/CLI.hpp>
#include <print>

#include "version.h"

int main(int argc, char** argv) {
  CLI::App app{"Reads OwlView's C++ through Clang into a database"};
  app.set_version_flag("--version", codeindex::version());
  CLI11_PARSE(app, argc, argv);
  std::println("{}", app.help());
  return 0;
}

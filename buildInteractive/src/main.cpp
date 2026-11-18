// ./build: buildApk.py's arguments (letters, long names or words), or alone
// the menu.
#include <cstdlib>
#include <filesystem>
#include <print>
#include <span>
#include <string>
#include <vector>

#include "options.hpp"

namespace {

using build_interactive::Options;

constexpr std::string_view kTermuxPrefix = "/data/data/com.termux/files/usr";

// common.py's on_pc(): no Termux under this (natively or in its Fedora
// container, which sees Termux's folders too) and no `native` to reach it.
bool on_pc() {
  std::error_code error;
  if (std::filesystem::is_directory(kTermuxPrefix, error)) return false;
  const char* path = std::getenv("PATH");
  std::string_view dirs = path == nullptr ? "" : path;
  while (!dirs.empty()) {
    const auto colon = dirs.find(':');
    const std::filesystem::path dir(dirs.substr(0, colon));
    if (std::filesystem::exists(dir / "native", error)) return false;
    if (colon == std::string_view::npos) break;
    dirs.remove_prefix(colon + 1);
  }
  return true;
}

// For tests/cli_drift.py: the table, one option a line, tab-separated.
void list_options() {
  for (const auto& spec : build_interactive::option_table()) {
    std::println(
        "{}\t{}\t{}\t{}\t{}\t{}",
        spec.letter == '\0' ? std::string() : std::string(1, spec.letter),
        spec.name, spec.alias, spec.takes_value ? 1 : 0, spec.metavar,
        spec.stage == build_interactive::Stage::kHidden ? 1 : 0);
  }
}

int fail(std::string_view message) {
  std::println(stderr, "./build: error: {}", message);
  return 2;
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  if (args.size() == 1 && args[0] == "--list-options") {
    list_options();
    return 0;
  }
  auto parsed = build_interactive::parse_args(args);
  if (!parsed) return fail(parsed.error());
  Options& options = *parsed;
  if (options.has("help")) {
    std::print("{}", build_interactive::help_text());
    return 0;
  }
  if (options.has("usage") || args.empty()) {
    std::print("{}", build_interactive::usage_text());
    return 0;
  }
  if (auto error = build_interactive::check(options, on_pc())) {
    return fail(*error);
  }
  if (auto missing = build_interactive::unported(options); !missing.empty()) {
    return fail(build_interactive::unported_message(*missing.front()));
  }
  return fail("the build steps aren't ported yet: ./buildApk.py " +
              build_interactive::shell_join(build_interactive::compose_args(
                  options, build_interactive::Spelling::kDashes)));
}

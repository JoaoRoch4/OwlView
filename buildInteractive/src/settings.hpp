// The menu's choices between runs (reflect-cpp, the user's request), in
// .buildInteractive.json at the app's root (ignored by git), which both
// sides read.
#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace build_interactive {

inline constexpr std::string_view kSettingsFile = ".buildInteractive.json";

struct Settings {
  // The menu's last choice as the words of its command line ("max", "jobs",
  // "2"): read back through parse_args(), as a command line is.
  std::vector<std::string> args;
  // The wireless debugging port that worked last; empty for none.
  std::string adb_port;

  bool operator==(const Settings&) const = default;
};

// The settings in file: the defaults when there is none, an error when it
// can't be read (a field missing takes its default).
std::expected<Settings, std::string> load_settings(
    const std::filesystem::path& file);

// Writes them whole (a new file renamed over the old one); the error, if
// any.
std::optional<std::string> save_settings(const std::filesystem::path& file,
                                         const Settings& settings);

}  // namespace build_interactive

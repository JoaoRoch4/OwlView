#include "settings.hpp"

#include <format>
#include <fstream>
#include <iterator>
#include <rfl/DefaultIfMissing.hpp>
#include <rfl/json.hpp>
#include <system_error>

namespace build_interactive {

std::expected<Settings, std::string> load_settings(
    const std::filesystem::path& file) {
  std::error_code error;
  if (!std::filesystem::exists(file, error)) return Settings{};
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::unexpected(std::format("can't read {}", file.string()));
  const std::string text{std::istreambuf_iterator<char>(in),
                         std::istreambuf_iterator<char>()};
  auto read = rfl::json::read<Settings, rfl::DefaultIfMissing>(text);
  if (!read) {
    return std::unexpected(
        std::format("{}: {}", file.string(), read.error().what()));
  }
  return *read;
}

std::optional<std::string> save_settings(const std::filesystem::path& file,
                                         const Settings& settings) {
  std::filesystem::path temporary = file;
  temporary += ".new";
  {
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    out << rfl::json::write(settings, YYJSON_WRITE_PRETTY) << '\n';
    if (!out) return std::format("can't write {}", temporary.string());
  }
  std::error_code error;
  std::filesystem::rename(temporary, file, error);
  if (error) {
    return std::format("can't replace {}: {}", file.string(), error.message());
  }
  return std::nullopt;
}

}  // namespace build_interactive

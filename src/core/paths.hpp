#pragma once

#include <filesystem>

namespace cs::core {

struct RuntimePaths {
  std::filesystem::path exe_dir{};
  std::filesystem::path assets_dir{};
  std::filesystem::path data_dir{};
  std::filesystem::path audio_dir{};
  std::filesystem::path config_path{};
  std::filesystem::path save_dir{};
};

/// Returns the directory containing the running executable.
[[nodiscard]] std::filesystem::path executable_dir();

/// Resolves standalone assets/, data/, audio/, Config.dat, and saves/ paths.
[[nodiscard]] RuntimePaths resolve_runtime_paths(
    const std::filesystem::path& data_dir_override,
    const std::filesystem::path& audio_dir_override,
    const std::filesystem::path& config_override,
    const std::filesystem::path& save_dir_override);

}  // namespace cs::core

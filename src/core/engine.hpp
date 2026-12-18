#pragma once

#include <filesystem>

namespace cs::core {

struct EngineOptions {
  std::filesystem::path data_dir{};   // Empty -> <exe_dir>/assets/data
  std::filesystem::path audio_dir{};  // Empty -> <exe_dir>/assets/audio
  std::filesystem::path config_path{};
  std::filesystem::path save_dir{};  // Empty -> <exe_dir>/saves
  int stage_id = 13;                 // Stage 13 = Start Point (0x41D550)
  bool start_in_action = false;
  bool windowed_override = false;
  bool headless_smoke = false;
};

[[nodiscard]] int run(const EngineOptions& options);

}  // namespace cs::core

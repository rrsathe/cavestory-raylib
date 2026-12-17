#pragma once

#include <filesystem>

namespace cs::core {

struct EngineOptions {
    std::filesystem::path data_dir = "D:/rea-work/CaveStory/data";
    std::filesystem::path config_path; // Empty -> <data_dir>/../Config.dat
    std::filesystem::path exe_path;    // Empty -> <data_dir>/../Doukutsu.exe
    std::filesystem::path save_dir;    // Empty -> <cwd>/saves (never touches data_dir)
    int stage_id = 13;                 // Stage 13 = Start Point (0x41D550)
    bool start_in_action = false;
    bool windowed_override = false;
    bool headless_smoke = false;
};

int run(const EngineOptions& options);

} // namespace cs::core

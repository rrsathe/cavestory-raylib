#pragma once

#include <filesystem>

namespace cs::core {

struct EngineOptions {
    std::filesystem::path data_dir = "D:/rea-work/CaveStory/data";
    std::filesystem::path config_path; // Empty -> <data_dir>/../Config.dat
    bool windowed_override = false;
    bool headless_smoke = false;
};

int run(const EngineOptions& options);

} // namespace cs::core

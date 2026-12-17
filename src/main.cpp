#include "core/engine.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>

int main(int argc, char* argv[]) {
    cs::core::EngineOptions options;

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--headless-smoke") {
            options.headless_smoke = true;
        } else if (arg == "--windowed") {
            options.windowed_override = true;
        } else if (arg == "--start-action") {
            options.start_in_action = true;
        } else if (arg == "--data-dir" && i + 1 < argc) {
            options.data_dir = argv[++i];
        } else if (arg == "--config" && i + 1 < argc) {
            options.config_path = argv[++i];
        } else if (arg == "--exe" && i + 1 < argc) {
            options.exe_path = argv[++i];
        } else if (arg == "--save-dir" && i + 1 < argc) {
            options.save_dir = argv[++i];
        } else if (arg == "--stage" && i + 1 < argc) {
            options.stage_id = std::atoi(argv[++i]);
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: cavestory-raylib [--data-dir <path>] [--config <path>] [--exe <path>] "
                         "[--save-dir <path>] [--stage <id>] [--start-action] [--windowed] [--headless-smoke]\n";
            return 0;
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << '\n';
            return 2;
        }
    }

    return cs::core::run(options);
}

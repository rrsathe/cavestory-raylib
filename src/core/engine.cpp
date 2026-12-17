#include "core/engine.hpp"

#include "audio/audio.hpp"
#include "core/config.hpp"
#include "core/game_mode.hpp"
#include "core/input.hpp"
#include "core/timing.hpp"
#include "formats/assets.hpp"
#include "render/renderer.hpp"
#include "sim/world.hpp"

#include <raylib.h>

#include <iostream>
#include <string>

namespace cs::core {
namespace {

bool run_headless_smoke(const formats::DataRootReport& report,
                        const std::filesystem::path& config_path,
                        const ConfigData& cfg,
                        bool loaded_cfg,
                        const ActionBindings& bindings) {
    if (!report.valid) {
        std::cerr << "[FAIL] Invalid data_dir: " << report.data_dir << '\n';
        return false;
    }

    if (!loaded_cfg ||
        cfg.proof != kConfigProof ||
        cfg.font_name != "Courier New" ||
        cfg.display_mode != DisplayMode::Fullscreen16 ||
        !cfg.use_joystick ||
        cfg.joystick_button != std::array<std::int32_t, 8>{2, 1, 5, 6, 3, 4, 6, 3}) {
        std::cerr << "[FAIL] Config.dat check failed for " << config_path << '\n';
        return false;
    }

    // Verify InputState rising-edge triggers (GetTrg 0x4122E0) and default bindings.
    if (bindings.jump != KeyMask::kZ || bindings.shot != KeyMask::kX || bindings.ok != KeyMask::kZ) {
        std::cerr << "[FAIL] ActionBindings mismatch\n";
        return false;
    }
    InputState input;
    input.held = KeyMask::kZ;
    input.update_triggers();
    if (input.triggered != KeyMask::kZ) {
        std::cerr << "[FAIL] Rising-edge trigger mismatch\n";
        return false;
    }
    input.update_triggers();
    if (input.triggered != 0) {
        std::cerr << "[FAIL] Held key re-triggered unexpectedly\n";
        return false;
    }

    // Verify FixedStepClock 20 ms cadence and 100 ms resync clamp (Flip_SystemTask 0x40B340).
    FixedStepClock clock;
    clock.reset(1000);
    if (clock.advance_step(1010) != 10 || clock.advance_step(1020) != 0 || clock.advance_step(1035) != 5) {
        std::cerr << "[FAIL] FixedStepClock 20ms cadence mismatch\n";
        return false;
    }
    if (clock.advance_step(1200) != 0 || clock.advance_step(1215) != 5) {
        std::cerr << "[FAIL] FixedStepClock 100ms resync clamp mismatch\n";
        return false;
    }

    // Verify GameStateMachine: Opening -> Title -> Action -> Escape(F2) -> Opening -> Escape(ESC) -> Quit.
    GameStateMachine gsm;
    InputState sim_in;
    sim_in.held = bindings.ok;
    sim_in.update_triggers();
    gsm.step(sim_in, bindings); // triggers opening_finishing_
    sim_in.held = 0;
    sim_in.update_triggers();
    for (std::uint32_t i = 0; i < GameStateMachine::kOpeningBlackTicks; ++i) {
        gsm.step(sim_in, bindings);
    }
    if (gsm.mode() != GameMode::Title) {
        std::cerr << "[FAIL] Expected Title after Opening\n";
        return false;
    }
    for (std::uint32_t i = 0; i < GameStateMachine::kTitleInputDelayTicks; ++i) {
        gsm.step(sim_in, bindings);
    }
    sim_in.held = bindings.ok;
    sim_in.update_triggers();
    gsm.step(sim_in, bindings);
    if (gsm.mode() != GameMode::Action) {
        std::cerr << "[FAIL] Expected Action after Title OK\n";
        return false;
    }
    sim_in.held = KeyMask::kEscape;
    sim_in.update_triggers();
    gsm.step(sim_in, bindings);
    if (!gsm.is_escape_open()) {
        std::cerr << "[FAIL] Expected Escape overlay in Action\n";
        return false;
    }
    sim_in.held = KeyMask::kF2;
    sim_in.update_triggers();
    gsm.step(sim_in, bindings);
    if (gsm.mode() != GameMode::Opening || gsm.is_escape_open()) {
        std::cerr << "[FAIL] Expected Opening after Escape F2\n";
        return false;
    }
    sim_in.held = KeyMask::kEscape;
    sim_in.update_triggers();
    gsm.step(sim_in, bindings); // opens escape
    sim_in.held = 0;
    sim_in.update_triggers();
    sim_in.held = KeyMask::kEscape;
    sim_in.update_triggers();
    gsm.step(sim_in, bindings); // ESC again quits
    if (gsm.mode() != GameMode::Quit) {
        std::cerr << "[FAIL] Expected Quit after Escape ESC\n";
        return false;
    }

    sim::World world;
    world.step_placeholder();
    TraceLog(LOG_INFO, "cavestory-raylib Phase 1 headless smoke passed (tick=%llu)",
             static_cast<unsigned long long>(world.tick_count));
    return true;
}

} // namespace

int run(const EngineOptions& options) {
    const auto report = formats::probe_data_root(options.data_dir);
    const std::filesystem::path game_root = options.data_dir.parent_path();
    const std::filesystem::path config_path =
        options.config_path.empty() ? (game_root / "Config.dat") : options.config_path;

    ConfigData cfg;
    const bool loaded_cfg = load_config_data(config_path, cfg);
    if (!loaded_cfg) {
        cfg = default_config_data();
    }

    std::error_code ec;
    const bool weapon_swap_reverse = std::filesystem::is_regular_file(game_root / "s_reverse", ec);
    const ActionBindings bindings = build_action_bindings(cfg, weapon_swap_reverse);

    std::cout << "raylib version: " << RAYLIB_VERSION << '\n';
    std::cout << "data_dir: " << report.data_dir.string()
              << " (valid=" << (report.valid ? "true" : "false")
              << ", files=" << report.file_count << ")\n";
    std::cout << "config: " << config_path.string()
              << " (loaded=" << (loaded_cfg ? "true" : "false")
              << ", font='" << cfg.font_name << "'"
              << ", display_mode=" << static_cast<int>(cfg.display_mode)
              << ", mag=" << cfg.magnification() << "x"
              << ", joystick=" << (cfg.use_joystick ? "on" : "off") << ")\n";

    if (options.headless_smoke) {
        return run_headless_smoke(report, config_path, cfg, loaded_cfg, bindings) ? 0 : 1;
    }

    if (!report.valid) {
        std::cerr << "Error: invalid Cave Story data directory: " << report.data_dir << '\n';
        return 1;
    }

    render::PresenterConfig presenter_cfg;
    presenter_cfg.window_scale = cfg.magnification();
    presenter_cfg.fullscreen = cfg.is_fullscreen() && !options.windowed_override;

    render::Renderer renderer;
    if (!renderer.init(presenter_cfg)) {
        std::cerr << "Error: failed to initialize renderer\n";
        return 1;
    }

    audio::AudioEngine audio;
    audio.init();

    FixedStepClock clock;
    clock.reset(clock.elapsed_ms());
    InputState input;
    GameStateMachine gsm;
    sim::World world;

    const std::string cfg_summary =
        "Font: " + (cfg.font_name.empty() ? std::string("<default>") : cfg.font_name) +
        " | 320x240 @ 50Hz";

    while (!renderer.should_close() && gsm.mode() != GameMode::Quit) {
        clock.wait_for_next_tick();
        input.poll_raylib(bindings, cfg.use_joystick);
        input.update_triggers();
        gsm.step(input, bindings);
        if (gsm.mode() == GameMode::Action && !gsm.is_escape_open()) {
            world.step_placeholder();
        }
        const int fps = clock.record_frame_and_get_fps(clock.elapsed_ms());
        renderer.render_phase1_frame(gsm, fps, input.held, cfg_summary);
    }

    audio.shutdown();
    renderer.shutdown();
    return 0;
}

} // namespace cs::core

#include "core/engine.hpp"

#include "audio/audio.hpp"
#include "core/config.hpp"
#include "core/game_mode.hpp"
#include "core/input.hpp"
#include "core/timing.hpp"
#include "formats/assets.hpp"
#include "formats/pbm.hpp"
#include "formats/pe_resources.hpp"
#include "formats/stage_data.hpp"
#include "formats/tsc.hpp"
#include "render/renderer.hpp"
#include "render/stage_scene.hpp"
#include "sim/world.hpp"

#include <raylib.h>

#include <iostream>
#include <string>
#include <vector>

namespace cs::core {
namespace {

bool run_phase1_smoke(const formats::DataRootReport& report,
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

    GameStateMachine gsm;
    InputState sim_in;
    sim_in.held = bindings.ok;
    sim_in.update_triggers();
    gsm.step(sim_in, bindings);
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
    gsm.step(sim_in, bindings);
    sim_in.held = 0;
    sim_in.update_triggers();
    sim_in.held = KeyMask::kEscape;
    sim_in.update_triggers();
    gsm.step(sim_in, bindings);
    if (gsm.mode() != GameMode::Quit) {
        std::cerr << "[FAIL] Expected Quit after Escape ESC\n";
        return false;
    }

    return true;
}

bool run_phase2_smoke(const std::filesystem::path& data_dir,
                      const formats::PeResourceArchive& pe,
                      const std::vector<formats::StageTableEntry>& stage_table,
                      const formats::NpcTable& npc_table,
                      int stage_id) {
    // 1. PE resources: 42 ORG + 1 WAVE100
    const auto orgs = pe.list_by_type("ORG");
    const auto waves = pe.list_by_type("WAVE");
    const auto access_org = pe.find("ORG", "ACCESS");
    const auto wave100 = pe.find("WAVE", "WAVE100");
    if (orgs.size() != 42 || waves.size() != 1 || !access_org || !wave100 || wave100->size != 25600) {
        std::cerr << "[FAIL] PE ORG/WAVE resource inventory mismatch\n";
        return false;
    }
    const auto access_bytes = pe.read_payload(*access_org);
    if (access_bytes.size() != 1138 ||
        std::string_view(reinterpret_cast<const char*>(access_bytes.data()), 6) != "Org-02") {
        std::cerr << "[FAIL] ORG[ACCESS] magic/size mismatch\n";
        return false;
    }

    // 2. Stage table (95 entries, Stage 13 = Start Point)
    if (stage_table.size() != formats::kStageTableCount ||
        stage_id < 0 || static_cast<std::size_t>(stage_id) >= stage_table.size()) {
        std::cerr << "[FAIL] Stage table size or stage_id out of range\n";
        return false;
    }
    const auto& st13 = stage_table[13];
    if (st13.name != "Start Point" || st13.parts != "Cave" || st13.map != "Start" ||
        st13.back != "bk0" || st13.npc != "Cemet" || st13.bk_type != 4) {
        std::cerr << "[FAIL] Stage 13 gTMT fields mismatch\n";
        return false;
    }

    // 3. PBM loader (1-bit, 4-bit, color-key, "(C)Pixel" footer)
    formats::PbmImage prt_cave, mychar, bk0, npc_sym;
    if (!formats::load_pbm(data_dir / "Stage" / "PrtCave.pbm", prt_cave) ||
        prt_cave.width != 256 || prt_cave.height != 80 || prt_cave.bits_per_pixel != 4 ||
        !prt_cave.has_pixel_footer) {
        std::cerr << "[FAIL] PrtCave.pbm parse failed\n";
        return false;
    }
    bool saw_trans = false, saw_opaque = false;
    for (std::size_t i = 3; i < prt_cave.rgba.size(); i += 4) {
        if (prt_cave.rgba[i] == 0) saw_trans = true;
        if (prt_cave.rgba[i] == 255) saw_opaque = true;
    }
    if (!saw_trans || !saw_opaque) {
        std::cerr << "[FAIL] PrtCave.pbm color-key transparency check failed\n";
        return false;
    }
    if (!formats::load_pbm(data_dir / "MyChar.pbm", mychar) || mychar.width != 200 || mychar.height != 64 ||
        !formats::load_pbm(data_dir / "bk0.pbm", bk0) || bk0.width != 64 || bk0.height != 64 || bk0.bits_per_pixel != 1 ||
        !formats::load_pbm(data_dir / "Npc" / "NpcSym.pbm", npc_sym) || npc_sym.width != 320 || npc_sym.height != 240) {
        std::cerr << "[FAIL] MyChar/bk0/NpcSym PBM parse failed\n";
        return false;
    }

    // 4. PXM, PXA, PXE, npc.tbl, TSC via StageScene::load (CPU-side only)
    render::StageScene scene;
    if (!scene.load(data_dir, stage_table[static_cast<std::size_t>(stage_id)], stage_id, npc_table)) {
        std::cerr << "[FAIL] StageScene::load failed\n";
        return false;
    }
    if (scene.map().width != 21 || scene.map().height != 16 || scene.map().version != 16) {
        std::cerr << "[FAIL] Start.pxm dimensions mismatch\n";
        return false;
    }
    if (scene.entities().entities.size() != 7 ||
        scene.entities().entities[0].x != 10 || scene.entities().entities[0].y != 3 ||
        scene.entities().entities[0].event_num != 100 || scene.entities().entities[0].code_char != 18 ||
        scene.entities().entities[0].bits != 0x2000) {
        std::cerr << "[FAIL] Start.pxe entities mismatch\n";
        return false;
    }
    if (npc_table.entries.size() != 361 ||
        npc_table.entries[16].surf != 20 || npc_table.entries[16].view.front != 8 ||
        npc_table.entries[18].view.top != 16) {
        std::cerr << "[FAIL] npc.tbl parse mismatch\n";
        return false;
    }

    const auto* ev200 = scene.script().find_event(200);
    const auto* ev90 = scene.script().find_event(90);
    if (!ev200 || !ev90 ||
        ev200->body.find("From somewhere, a transmission...") == std::string::npos) {
        std::cerr << "[FAIL] Start.tsc decrypted event check failed\n";
        return false;
    }
    bool found_tra = false;
    for (const auto& cmd : ev200->commands) {
        if (cmd.code == "TRA" && cmd.arg_count == 4 &&
            cmd.args[0] == 18 && cmd.args[1] == 500 && cmd.args[2] == 2 && cmd.args[3] == 0) {
            found_tra = true;
        }
    }
    if (!found_tra) {
        std::cerr << "[FAIL] Start.tsc #0200 <TRA command check failed\n";
        return false;
    }

    std::cout << "phase2_smoke: ORG=" << orgs.size()
              << " WAVE=" << waves.size()
              << " stages=" << stage_table.size()
              << " npc_types=" << npc_table.entries.size()
              << " stage13='" << st13.name << "' (" << scene.map().width << "x" << scene.map().height
              << ", pxe=" << scene.entities().entities.size()
              << ", tsc_events=" << scene.script().events.size() << ")\n";
    return true;
}

} // namespace

int run(const EngineOptions& options) {
    const auto report = formats::probe_data_root(options.data_dir);
    const std::filesystem::path game_root = options.data_dir.parent_path();
    const std::filesystem::path config_path =
        options.config_path.empty() ? (game_root / "Config.dat") : options.config_path;
    const std::filesystem::path exe_path =
        options.exe_path.empty() ? (game_root / "Doukutsu.exe") : options.exe_path;

    ConfigData cfg;
    const bool loaded_cfg = load_config_data(config_path, cfg);
    if (!loaded_cfg) {
        cfg = default_config_data();
    }

    std::error_code ec;
    const bool weapon_swap_reverse = std::filesystem::is_regular_file(game_root / "s_reverse", ec);
    const ActionBindings bindings = build_action_bindings(cfg, weapon_swap_reverse);

    formats::PeResourceArchive pe;
    std::vector<formats::StageTableEntry> stage_table;
    formats::NpcTable npc_table;
    const bool loaded_pe = pe.load(exe_path) && formats::load_stage_table_from_exe(pe, stage_table);
    const bool loaded_npc = formats::load_npc_table(options.data_dir / "npc.tbl", npc_table);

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
        if (!run_phase1_smoke(report, config_path, cfg, loaded_cfg, bindings)) {
            return 1;
        }
        if (!loaded_pe || !loaded_npc ||
            !run_phase2_smoke(options.data_dir, pe, stage_table, npc_table, options.stage_id)) {
            return 1;
        }
        sim::World world;
        world.step_placeholder();
        TraceLog(LOG_INFO, "cavestory-raylib Phase 2 / Milestone 1 headless smoke passed (tick=%llu)",
                 static_cast<unsigned long long>(world.tick_count));
        return 0;
    }

    if (!report.valid || !loaded_pe || !loaded_npc ||
        options.stage_id < 0 || static_cast<std::size_t>(options.stage_id) >= stage_table.size()) {
        std::cerr << "Error: failed to load Cave Story assets from " << options.data_dir << '\n';
        return 1;
    }

    render::StageScene scene;
    if (!scene.load(options.data_dir, stage_table[static_cast<std::size_t>(options.stage_id)],
                    options.stage_id, npc_table)) {
        std::cerr << "Error: failed to load stage " << options.stage_id << '\n';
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

    if (!scene.upload_textures()) {
        std::cerr << "Error: failed to upload stage textures\n";
        renderer.shutdown();
        return 1;
    }

    audio::AudioEngine audio;
    audio.init();

    FixedStepClock clock;
    clock.reset(clock.elapsed_ms());
    InputState input;
    GameStateMachine gsm;
    if (options.start_in_action) {
        // Fast-forward FSM to Action mode for Milestone 1 visual inspection.
        InputState tmp;
        tmp.held = bindings.ok;
        tmp.update_triggers();
        gsm.step(tmp, bindings);
        tmp.held = 0;
        tmp.update_triggers();
        for (std::uint32_t i = 0; i < GameStateMachine::kOpeningBlackTicks + GameStateMachine::kTitleInputDelayTicks; ++i) {
            gsm.step(tmp, bindings);
        }
        tmp.held = bindings.ok;
        tmp.update_triggers();
        gsm.step(tmp, bindings);
    }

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
            scene.update_preview(input.held, bindings);
            world.step_placeholder();
        }
        const int fps = clock.record_frame_and_get_fps(clock.elapsed_ms());
        renderer.render_frame(gsm, &scene, fps, input.held, cfg_summary);
    }

    scene.unload_textures();
    audio.shutdown();
    renderer.shutdown();
    return 0;
}

} // namespace cs::core

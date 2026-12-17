#include "core/engine.hpp"

#include "audio/audio.hpp"
#include "audio/organya.hpp"
#include "audio/pixtone.hpp"
#include "core/config.hpp"
#include "core/game_mode.hpp"
#include "core/input.hpp"
#include "core/timing.hpp"
#include "formats/assets.hpp"
#include "formats/pbm.hpp"
#include "formats/pe_resources.hpp"
#include "formats/profile.hpp"
#include "formats/stage_data.hpp"
#include "formats/tsc.hpp"
#include "render/renderer.hpp"
#include "render/stage_scene.hpp"
#include "sim/map_collision.hpp"
#include "sim/world.hpp"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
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
                      const formats::NpcTable& npc_table) {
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

    if (stage_table.size() != formats::kStageTableCount) {
        std::cerr << "[FAIL] Stage table size mismatch\n";
        return false;
    }
    const auto& st13 = stage_table[13];
    if (st13.name != "Start Point" || st13.parts != "Cave" || st13.map != "Start" ||
        st13.back != "bk0" || st13.npc != "Cemet" || st13.bk_type != 4) {
        std::cerr << "[FAIL] Stage 13 gTMT fields mismatch\n";
        return false;
    }

    formats::PbmImage prt_cave, mychar, bk0, npc_sym;
    if (!formats::load_pbm(data_dir / "Stage" / "PrtCave.pbm", prt_cave) ||
        prt_cave.width != 256 || prt_cave.height != 80 || prt_cave.bits_per_pixel != 4 ||
        !prt_cave.has_pixel_footer) {
        std::cerr << "[FAIL] PrtCave.pbm parse failed\n";
        return false;
    }
    if (!formats::load_pbm(data_dir / "MyChar.pbm", mychar) || mychar.width != 200 || mychar.height != 64 ||
        !formats::load_pbm(data_dir / "bk0.pbm", bk0) || bk0.width != 64 || bk0.height != 64 || bk0.bits_per_pixel != 1 ||
        !formats::load_pbm(data_dir / "Npc" / "NpcSym.pbm", npc_sym) || npc_sym.width != 320 || npc_sym.height != 240) {
        std::cerr << "[FAIL] MyChar/bk0/NpcSym PBM parse failed\n";
        return false;
    }

    if (npc_table.entries.size() != 361 ||
        npc_table.entries[16].surf != 20 || npc_table.entries[16].view.front != 8 ||
        npc_table.entries[18].view.top != 16) {
        std::cerr << "[FAIL] npc.tbl parse mismatch\n";
        return false;
    }

    formats::PxmMap pxm;
    formats::PxaAttributes pxa;
    formats::PxeFile pxe;
    formats::TscScript tsc;
    if (!formats::load_pxm(data_dir / "Stage" / "Start.pxm", pxm) || pxm.width != 21 || pxm.height != 16 ||
        !formats::load_pxa(data_dir / "Stage" / "Cave.pxa", pxa) || pxa.attribute_at(pxm, -1, 0) != 0 ||
        !formats::load_pxe(data_dir / "Stage" / "Start.pxe", pxe) || pxe.entities.size() != 7 ||
        !formats::load_stage_tsc(data_dir, std::filesystem::path("Stage") / "Start.tsc", tsc)) {
        std::cerr << "[FAIL] Stage 13 PXM/PXA/PXE/TSC load failed\n";
        return false;
    }

    std::cout << "phase2_smoke: ORG=" << orgs.size()
              << " WAVE=" << waves.size()
              << " stages=" << stage_table.size()
              << " npc_types=" << npc_table.entries.size()
              << " stage13='" << st13.name << "' (" << pxm.width << "x" << pxm.height
              << ", pxe=" << pxe.entities.size()
              << ", tsc_events=" << tsc.events.size() << ")\n";
    return true;
}

bool run_phase3_smoke(const std::filesystem::path& data_dir,
                      const std::vector<formats::StageTableEntry>& stage_table,
                      const formats::NpcTable& npc_table,
                      const ActionBindings& bindings) {
    // 1. Gravity & floor-landing parity on synthetic 5x5 tilemap (floor at ty=3, attr=0x41)
    formats::PxmMap map;
    map.width = 5;
    map.height = 5;
    map.tiles.assign(25, 0);
    for (int x = 0; x < 5; ++x) {
        map.tiles[3u * 5u + static_cast<std::size_t>(x)] = 1; // floor
    }
    map.tiles[2u * 5u + 4u] = 1; // right wall at tx=4, ty=2
    map.tiles[3u * 5u + 2u] = 2; // 45-degree slope at tx=2, ty=3

    formats::PxaAttributes pxa;
    pxa.attrs[1] = 0x41; // solid block
    pxa.attrs[2] = 0x56; // floor slope (up-right)

    sim::Player p;
    p.init();
    p.set_position(1 * sim::kTileSubpixel, 1 * sim::kTileSubpixel);
    bool landed = false;
    for (int t = 0; t < 40; ++t) {
        p.act(true, 0, 0, bindings, 3);
        p.reset_flags();
        sim::hit_my_char_map(p, map, pxa, 0, bindings);
        if ((p.flag & sim::TileFlag::kHitBottom) != 0) {
            landed = true;
            break;
        }
    }
    if (!landed || p.ym != 0 || p.y != 2 * sim::kTileSubpixel) {
        std::cerr << "[FAIL] Gravity/floor-landing parity failed (y=" << p.y << ", ym=" << p.ym << ")\n";
        return false;
    }

    // 2. Variable jump-hold gravity (0x20 hold vs 0x50 release)
    sim::Player p_hold = p;
    sim::Player p_rel = p;
    p_hold.act(true, bindings.jump, bindings.jump, bindings, 3);
    p_rel.act(true, 0, bindings.jump, bindings, 3);
    // On tick 0: ym = -0x500 + 0x20 = -0x4E0 (hold) vs -0x500 + 0x50 = -0x4B0 (release)
    if (p_hold.ym != -0x4E0 || p_rel.ym != -0x4B0) {
        std::cerr << "[FAIL] Variable jump gravity mismatch (hold=" << p_hold.ym << ", rel=" << p_rel.ym << ")\n";
        return false;
    }

    // 3. Slope + Wall collision check
    p.set_position(2 * sim::kTileSubpixel + 0x400, 3 * sim::kTileSubpixel);
    p.ym = 0x100;
    p.reset_flags();
    sim::hit_my_char_map(p, map, pxa, 0, bindings);
    if ((p.flag & sim::TileFlag::kSlopeFloor3) == 0 || (p.flag & sim::TileFlag::kHitBottom) == 0) {
        std::cerr << "[FAIL] Slope 0x56 collision check failed (flag=0x" << std::hex << p.flag << std::dec << ")\n";
        return false;
    }

    p.set_position(4 * sim::kTileSubpixel - 0x1000, 2 * sim::kTileSubpixel);
    p.xm = 0x200;
    p.reset_flags();
    sim::hit_my_char_map(p, map, pxa, bindings.right, bindings);
    if ((p.flag & sim::TileFlag::kHitRight) == 0) {
        std::cerr << "[FAIL] Solid wall 0x41 collision check failed\n";
        return false;
    }

    // 4. World + TSC VM (<MSG/<NOD/<FL+0430 + #0100 <TRA0012:0091:0037:0011 -> First Cave)
    sim::World world;
    if (!world.init(data_dir, stage_table, npc_table) ||
        !world.transfer_stage(13, 200, 10, 8)) {
        std::cerr << "[FAIL] World::transfer_stage(13) failed\n";
        return false;
    }
    // Step #0200 until WaitNod (<NOD after "From somewhere, a transmission...")
    for (int t = 0; t < 300 && world.tsc_vm().mode() != sim::TscMode::WaitNod; ++t) {
        world.step(bindings.ok, 0, bindings);
    }
    if (world.tsc_vm().mode() != sim::TscMode::WaitNod ||
        world.tsc_vm().textbox().lines[1].find("From somewhere") == std::string::npos) {
        std::cerr << "[FAIL] TSC #0200 <MSG/<NOD execution failed\n";
        return false;
    }
    // Advance past <NOD -> <CLO -> <FL+0430 -> <TRA0018:0500:0002:0000 (Grasstown Shelter)
    world.step(bindings.ok, bindings.ok, bindings);
    for (int t = 0; t < 20 && world.stage_id() == 13; ++t) {
        world.step(0, 0, bindings);
    }
    if (world.stage_id() != 18 || !world.get_flag(430)) {
        std::cerr << "[FAIL] TSC #0200 <FL+0430 / <TRA0018 failed (stage=" << world.stage_id() << ")\n";
        return false;
    }

    // Test #0100 on Start Point -> First Cave (stage 12)
    world.transfer_stage(13, 100, 10, 3);
    for (int t = 0; t < 60 && world.stage_id() == 13; ++t) {
        world.step(0, 0, bindings);
    }
    if (world.stage_id() != 12 ||
        world.player().x != 37 * sim::kTileSubpixel ||
        world.player().y != 11 * sim::kTileSubpixel) {
        std::cerr << "[FAIL] TSC #0100 <TRA0012 transition failed\n";
        return false;
    }

    // 5. Polar Star shooting & EXP level-up (Lv1 -> Lv2 at 10 EXP)
    world.weapons().add_weapon(2, 0);
    if (!world.weapons().try_shoot(world.player(), bindings.shot, bindings)) {
        std::cerr << "[FAIL] Polar Star try_shoot failed\n";
        return false;
    }
    world.weapons().add_exp(10);
    const auto* w = world.weapons().current_weapon();
    if (!w || w->code != 2 || w->level != 2 || w->exp != 0) {
        std::cerr << "[FAIL] Polar Star EXP level-up check failed\n";
        return false;
    }

    std::cout << "phase3_smoke: physics=OK slopes=OK tsc_tra=Stage13->Stage18->Stage12 polar_star_lv="
              << w->level << " ticks=" << world.tick_count() << '\n';
    return true;
}

bool run_phase4_smoke(const std::filesystem::path& data_dir,
                      const formats::PeResourceArchive& pe,
                      const std::vector<formats::StageTableEntry>& stage_table,
                      const formats::NpcTable& npc_table,
                      const ActionBindings& bindings) {
    // 1. Profile.dat round-trip (exact 0x604 = 1540 bytes, "Do041220" + "FLAG")
    sim::World w_save;
    if (!w_save.init(data_dir, stage_table, npc_table) ||
        !w_save.transfer_stage(12, 0, 15, 9)) {
        std::cerr << "[FAIL] Phase 4 World init failed\n";
        return false;
    }
    w_save.set_bgm(21);
    w_save.player().direct = 0;
    w_save.player().max_life = 15;
    w_save.player().life = 12;
    w_save.player().star = 2;
    w_save.player().equip = 0x10;
    w_save.weapons().add_weapon(2, 0);
    w_save.weapons().add_exp(10); // Polar Star Lv2
    w_save.add_item(2);           // Map System
    w_save.add_item(1);           // Arthur's Key
    w_save.add_permit_stage(1, 6001);
    w_save.set_flag(430, true);
    w_save.set_flag(1000, true);
    w_save.set_flag(7999, true);

    const std::filesystem::path tmp_profile =
        std::filesystem::temp_directory_path() / "cavestory_raylib_smoke_profile.dat";
    std::error_code ec;
    std::filesystem::remove(tmp_profile, ec);

    if (!w_save.save_profile_to(tmp_profile)) {
        std::cerr << "[FAIL] save_profile_to failed\n";
        return false;
    }

    std::vector<std::uint8_t> raw_profile;
    {
        std::ifstream in(tmp_profile, std::ios::binary | std::ios::ate);
        if (!in) {
            std::cerr << "[FAIL] Failed to reopen temp Profile.dat\n";
            return false;
        }
        const auto sz = static_cast<std::size_t>(in.tellg());
        raw_profile.resize(sz);
        in.seekg(0);
        in.read(reinterpret_cast<char*>(raw_profile.data()), static_cast<std::streamsize>(sz));
    }
    if (raw_profile.size() != formats::kProfileSize ||
        std::memcmp(raw_profile.data(), "Do041220", 8) != 0 ||
        std::memcmp(raw_profile.data() + 0x218, "FLAG", 4) != 0) {
        std::cerr << "[FAIL] Profile.dat size/magic mismatch (" << raw_profile.size() << " bytes)\n";
        std::filesystem::remove(tmp_profile, ec);
        return false;
    }

    sim::World w_load;
    if (!w_load.init(data_dir, stage_table, npc_table) ||
        !w_load.load_profile_from(tmp_profile)) {
        std::cerr << "[FAIL] load_profile_from failed\n";
        std::filesystem::remove(tmp_profile, ec);
        return false;
    }
    std::filesystem::remove(tmp_profile, ec);

    const auto* loaded_wpn = w_load.weapons().current_weapon();
    if (w_load.stage_id() != 12 ||
        w_load.last_bgm() != 21 ||
        w_load.player().x != 15 * sim::kTileSubpixel ||
        w_load.player().y != 9 * sim::kTileSubpixel ||
        w_load.player().max_life != 15 ||
        w_load.player().life != 12 ||
        w_load.player().equip != 0x10u ||
        !loaded_wpn || loaded_wpn->code != 2 || loaded_wpn->level != 2 ||
        !w_load.has_item(2) || !w_load.has_item(1) ||
        w_load.permit_stages()[0].index != 1 || w_load.permit_stages()[0].event != 6001 ||
        !w_load.get_flag(430) || !w_load.get_flag(1000) || !w_load.get_flag(7999) ||
        w_load.get_flag(431)) {
        std::cerr << "[FAIL] Profile.dat round-trip field mismatch\n";
        return false;
    }

    // 2. PixTone + Organya headless PCM synthesis check
    audio::AudioEngine audio_cpu;
    if (!audio_cpu.load_assets(pe)) {
        std::cerr << "[FAIL] AudioEngine::load_assets failed\n";
        return false;
    }
    const auto& sfx_map = audio_cpu.pixtone_pcm();
    for (int id : {1, 15, 32, 150}) {
        const auto it = sfx_map.find(id);
        if (it == sfx_map.end() || it->second.empty()) {
            std::cerr << "[FAIL] Missing PixTone SFX " << id << '\n';
            return false;
        }
        const auto [mn, mx] = std::minmax_element(it->second.begin(), it->second.end());
        if (*mn == *mx) {
            std::cerr << "[FAIL] PixTone SFX " << id << " is flat/silent\n";
            return false;
        }
    }

    audio_cpu.change_music(21); // ACCESS
    std::vector<std::int16_t> pcm(audio::kOrganyaSampleRate * 2, 0);
    audio_cpu.organya().render_pcm(pcm.data(), audio::kOrganyaSampleRate, audio::kOrganyaSampleRate);
    int peak = 0;
    for (std::int16_t s : pcm) {
        peak = std::max(peak, std::abs(static_cast<int>(s)));
    }
    if (peak < 100) {
        std::cerr << "[FAIL] Organya BGM 21 rendered silent PCM (peak=" << peak << ")\n";
        return false;
    }

    audio_cpu.fade_music();
    for (int sec = 0; sec < 10; ++sec) {
        audio_cpu.organya().render_pcm(pcm.data(), audio::kOrganyaSampleRate, audio::kOrganyaSampleRate);
    }
    if (audio_cpu.organya().master_volume() != 0) {
        std::cerr << "[FAIL] Organya fadeout did not reach 0 volume\n";
        return false;
    }

    // 3. UI Mode parity: Camp (Q), MiniMap (W), StageSelect (<SLP), Water Air
    w_load.player().equip = 0; // clear Air Tank so water decrements air
    w_load.step(bindings.item, bindings.item, bindings);
    if (w_load.overlay().mode != sim::OverlayMode::Camp) {
        std::cerr << "[FAIL] Camp (Q) did not open\n";
        return false;
    }
    w_load.step(0, 0, bindings);
    w_load.step(bindings.cancel, bindings.cancel, bindings);
    if (w_load.overlay().mode != sim::OverlayMode::None) {
        std::cerr << "[FAIL] Camp did not close on cancel\n";
        return false;
    }

    w_load.step(bindings.map, bindings.map, bindings);
    if (w_load.overlay().mode != sim::OverlayMode::MiniMap) {
        std::cerr << "[FAIL] MiniMap (W) did not open with Map System\n";
        return false;
    }
    for (int t = 0; t < 15; ++t) {
        w_load.step(0, 0, bindings);
    }
    w_load.step(bindings.cancel, bindings.cancel, bindings);
    for (int t = 0; t < 12; ++t) {
        w_load.step(0, 0, bindings);
    }
    if (w_load.overlay().mode != sim::OverlayMode::None) {
        std::cerr << "[FAIL] MiniMap did not close cleanly\n";
        return false;
    }

    if (!w_load.open_stage_select() || w_load.overlay().mode != sim::OverlayMode::StageSelect) {
        std::cerr << "[FAIL] StageSelect (<SLP) failed to open\n";
        return false;
    }
    w_load.step(bindings.cancel, bindings.cancel, bindings);
    if (w_load.overlay().mode != sim::OverlayMode::None) {
        std::cerr << "[FAIL] StageSelect did not close on cancel\n";
        return false;
    }

    w_load.player().flag |= sim::TileFlag::kWater;
    const int air_before = w_load.player().air;
    w_load.player().act(false, 0, 0, bindings, 3);
    if (w_load.player().air != air_before - 1) {
        std::cerr << "[FAIL] Underwater air counter did not decrement\n";
        return false;
    }

    std::cout << "phase4_smoke: profile=1540B_OK pixtone_sfx=" << sfx_map.size()
              << " organya_peak=" << peak << " overlays=Camp/MiniMap/StageSelect_OK\n";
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
            !run_phase2_smoke(options.data_dir, pe, stage_table, npc_table)) {
            return 1;
        }
        if (!run_phase3_smoke(options.data_dir, stage_table, npc_table, bindings)) {
            return 1;
        }
        if (!run_phase4_smoke(options.data_dir, pe, stage_table, npc_table, bindings)) {
            return 1;
        }
        TraceLog(LOG_INFO, "cavestory-raylib Phase 4 headless smoke passed");
        return 0;
    }

    if (!report.valid || !loaded_pe || !loaded_npc ||
        options.stage_id < 0 || static_cast<std::size_t>(options.stage_id) >= stage_table.size()) {
        std::cerr << "Error: failed to load Cave Story assets from " << options.data_dir << '\n';
        return 1;
    }

    const std::filesystem::path save_dir =
        options.save_dir.empty() ? (std::filesystem::current_path() / "saves") : options.save_dir;
    const std::filesystem::path save_profile_path = save_dir / "Profile.dat";

    sim::World world;
    world.set_save_path(save_profile_path);
    if (!world.init(options.data_dir, std::move(stage_table), std::move(npc_table)) ||
        !world.transfer_stage(options.stage_id, 90, 10, 8)) {
        std::cerr << "Error: failed to initialize World for stage " << options.stage_id << '\n';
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

    render::StageScene scene;
    if (!scene.init_persistent_textures(options.data_dir) ||
        !scene.sync_stage_textures(options.data_dir, world)) {
        std::cerr << "Error: failed to load stage textures\n";
        renderer.shutdown();
        return 1;
    }

    audio::AudioEngine audio;
    audio.load_assets(pe);
    audio.init_device();

    FixedStepClock clock;
    clock.reset(clock.elapsed_ms());
    InputState input;
    GameStateMachine gsm;
    gsm.set_title_default_cursor(formats::profile_exists(save_profile_path) ? 1 : 0);
    if (options.start_in_action) {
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

    const std::string cfg_summary =
        "Font: " + (cfg.font_name.empty() ? std::string("<default>") : cfg.font_name) +
        " | 320x240 @ 50Hz";

    while (!renderer.should_close() && gsm.mode() != GameMode::Quit) {
        clock.wait_for_next_tick();
        input.poll_raylib(bindings, cfg.use_joystick);
        input.update_triggers();

        gsm.set_title_default_cursor(formats::profile_exists(save_profile_path) ? 1 : 0);
        gsm.step(input, bindings);

        if (gsm.entered_title_this_tick()) {
            audio.change_music(24); // Title BGM (Curly)
        }
        if (gsm.title_cursor_moved_this_tick()) {
            audio.play_sfx(1);
        }
        if (gsm.entered_action_this_tick()) {
            audio.play_sfx(18);
            if (gsm.title_cursor() == 1 && formats::profile_exists(save_profile_path)) {
                world.load_profile_from(save_profile_path);
            } else if (!options.start_in_action) {
                world.reset_new_game();
                world.transfer_stage(13, 200, 10, 8);
            }
        }

        if (gsm.mode() == GameMode::Action && !gsm.is_escape_open()) {
            world.step(input.held, input.triggered, bindings);
            scene.sync_stage_textures(options.data_dir, world);
            for (const auto& cmd : world.take_audio_commands()) {
                switch (cmd.type) {
                case sim::AudioCommandType::ChangeMusic:
                    audio.change_music(cmd.id);
                    break;
                case sim::AudioCommandType::FadeMusic:
                    audio.fade_music();
                    break;
                case sim::AudioCommandType::RecallMusic:
                    audio.recall_music();
                    break;
                case sim::AudioCommandType::PlaySfx:
                    audio.play_sfx(cmd.id, cmd.mode);
                    break;
                }
            }
        }
        audio.update();
        const int fps = clock.record_frame_and_get_fps(clock.elapsed_ms());
        renderer.render_frame(gsm, &scene, &world, fps, input.held, cfg_summary);
    }

    scene.unload_textures();
    audio.shutdown();
    renderer.shutdown();
    return 0;
}

} // namespace cs::core

#include "core/config.hpp"
#include "core/game_mode.hpp"
#include "core/input.hpp"
#include "core/timing.hpp"
#include "formats/stage_data.hpp"
#include "sim/map_collision.hpp"
#include "sim/player.hpp"
#include "sim/world.hpp"

#include <filesystem>
#include <iostream>

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << ": " #cond \
                << '\n';                                                  \
      return 1;                                                           \
    }                                                                     \
  } while (false)

int main() {
  const std::filesystem::path data_dir =
      std::filesystem::path(CAVESTORY_TEST_ASSETS_DIR) / "data";
  const auto cfg = cs::core::default_config_data();
  const auto bindings = cs::core::build_action_bindings(cfg, false);

  // 1. FixedStepClock 50Hz / 100ms resync clamp
  cs::core::FixedStepClock clock;
  clock.reset(1000);
  CHECK(clock.advance_step(1010) == 10);
  CHECK(clock.advance_step(1020) == 0);
  CHECK(clock.advance_step(1035) == 5);
  CHECK(clock.advance_step(1200) == 0);
  CHECK(clock.advance_step(1215) == 5);

  // 2. GameStateMachine transitions
  cs::core::GameStateMachine gsm;
  cs::core::InputState in;
  in.held = bindings.ok;
  in.update_triggers();
  gsm.step(in, bindings);
  in.held = 0;
  in.update_triggers();
  for (std::uint32_t i = 0; i < cs::core::GameStateMachine::kOpeningBlackTicks;
       ++i) {
    gsm.step(in, bindings);
  }
  CHECK(gsm.mode() == cs::core::GameMode::Title);
  for (std::uint32_t i = 0;
       i < cs::core::GameStateMachine::kTitleInputDelayTicks; ++i) {
    gsm.step(in, bindings);
  }
  in.held = bindings.ok;
  in.update_triggers();
  gsm.step(in, bindings);
  CHECK(gsm.mode() == cs::core::GameMode::Action);

  // 3. Gravity, variable jump hold, slopes & walls
  cs::formats::PxmMap map;
  map.width = 5;
  map.height = 5;
  map.tiles.assign(25, 0);
  for (int x = 0; x < 5; ++x) {
    map.tiles[3u * 5u + static_cast<std::size_t>(x)] = 1;
  }
  map.tiles[2u * 5u + 4u] = 1;
  map.tiles[3u * 5u + 2u] = 2;

  cs::formats::PxaAttributes pxa;
  pxa.attrs[1] = 0x41;
  pxa.attrs[2] = 0x56;

  cs::sim::Player p;
  p.init();
  p.set_position(1 * cs::sim::kTileSubpixel, 1 * cs::sim::kTileSubpixel);
  bool landed = false;
  for (int t = 0; t < 40; ++t) {
    p.act(true, 0, 0, bindings, 3);
    p.reset_flags();
    cs::sim::hit_my_char_map(p, map, pxa, 0, bindings);
    if ((p.flag & cs::sim::TileFlag::kHitBottom) != 0) {
      landed = true;
      break;
    }
  }
  CHECK(landed && p.ym == 0 && p.y == 2 * cs::sim::kTileSubpixel);

  cs::sim::Player p_hold = p;
  cs::sim::Player p_rel = p;
  p_hold.act(true, bindings.jump, bindings.jump, bindings, 3);
  p_rel.act(true, 0, bindings.jump, bindings, 3);
  CHECK(p_hold.ym == -0x4E0);
  CHECK(p_rel.ym == -0x4B0);

  // 4. World, TSC <TRA, Polar Star level-up, Overlays, Water Air
  const auto stage_table = cs::formats::builtin_stage_table();
  const auto npc_table = cs::formats::load_npc_table(data_dir / "npc.tbl");
  CHECK(npc_table.has_value());

  cs::sim::World world;
  CHECK(world.init(data_dir, stage_table, *npc_table));
  CHECK(world.transfer_stage(13, 200, 10, 8));
  for (int t = 0; t < 300 && world.tsc_vm().mode() != cs::sim::TscMode::WaitNod;
       ++t) {
    world.step(bindings.ok, 0, bindings);
  }
  CHECK(world.tsc_vm().mode() == cs::sim::TscMode::WaitNod);
  world.step(bindings.ok, bindings.ok, bindings);
  for (int t = 0; t < 20 && world.stage_id() == 13; ++t) {
    world.step(0, 0, bindings);
  }
  CHECK(world.stage_id() == 18 && world.get_flag(430));

  CHECK(world.transfer_stage(12, 0, 10, 8));
  world.set_game_flags(3);
  world.weapons().add_weapon(2, 0);
  CHECK(world.weapons().try_shoot(world.player(), bindings.shot, bindings));
  world.weapons().add_exp(10);
  const auto* w = world.weapons().current_weapon();
  CHECK(w != nullptr && w->code == 2 && w->level == 2);

  world.add_item(2);  // Map System
  world.step(bindings.item, bindings.item, bindings);
  CHECK(world.overlay().mode == cs::sim::OverlayMode::Camp);
  world.step(bindings.cancel, bindings.cancel, bindings);
  CHECK(world.overlay().mode == cs::sim::OverlayMode::None);

  world.step(bindings.map, bindings.map, bindings);
  CHECK(world.overlay().mode == cs::sim::OverlayMode::MiniMap);

  world.player().flag |= cs::sim::TileFlag::kWater;
  const int air_before = world.player().air;
  world.player().act(false, 0, 0, bindings, 3);
  CHECK(world.player().air == air_before - 1);

  std::cout << "test_sim: PASSED\n";
  return 0;
}

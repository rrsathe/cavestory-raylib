#include "core/config.hpp"
#include "formats/assets.hpp"
#include "formats/pbm.hpp"
#include "formats/profile.hpp"
#include "formats/stage_data.hpp"
#include "formats/tsc.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>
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
  const std::filesystem::path assets_dir(CAVESTORY_TEST_ASSETS_DIR);
  const std::filesystem::path data_dir = assets_dir / "data";

  // 1. Data root probe
  const auto report = cs::formats::probe_data_root(data_dir);
  CHECK(report.valid);
  CHECK(report.file_count >= 30);

  // 2. Built-in stage table (95 entries)
  const auto stages = cs::formats::builtin_stage_table();
  CHECK(stages.size() == cs::formats::kStageTableCount);
  CHECK(stages[13].name == "Start Point");
  CHECK(stages[13].parts == "Cave");
  CHECK(stages[13].map == "Start");
  CHECK(stages[13].back == "bk0");
  CHECK(stages[13].npc == "Cemet");
  CHECK(stages[13].bk_type == 4);

  // 3. PBM images
  const auto prt_cave =
      cs::formats::load_pbm(data_dir / "Stage" / "PrtCave.pbm");
  CHECK(prt_cave.has_value());
  CHECK(prt_cave->width == 256);
  CHECK(prt_cave->height == 80);
  CHECK(prt_cave->bits_per_pixel == 4);
  CHECK(prt_cave->has_pixel_footer);

  const auto bk0 = cs::formats::load_pbm(data_dir / "bk0.pbm");
  CHECK(bk0.has_value());
  CHECK(bk0->width == 64);
  CHECK(bk0->height == 64);
  CHECK(bk0->bits_per_pixel == 1);

  // 4. PXM / PXA / PXE / npc.tbl / TSC
  const auto pxm = cs::formats::load_pxm(data_dir / "Stage" / "Start.pxm");
  const auto pxa = cs::formats::load_pxa(data_dir / "Stage" / "Cave.pxa");
  const auto pxe = cs::formats::load_pxe(data_dir / "Stage" / "Start.pxe");
  const auto npc_tbl = cs::formats::load_npc_table(data_dir / "npc.tbl");
  const auto tsc = cs::formats::load_stage_tsc(
      data_dir, std::filesystem::path("Stage") / "Start.tsc");
  CHECK(pxm.has_value() && pxm->width == 21 && pxm->height == 16);
  CHECK(pxa.has_value() && pxa->attribute_at(*pxm, -1, 0) == 0);
  CHECK(pxe.has_value() && pxe->entities.size() == 7);
  CHECK(npc_tbl.has_value() && npc_tbl->entries.size() == 361);
  CHECK(npc_tbl->entries[16].surf == 20);
  CHECK(tsc.has_value() && tsc->find_event(200) != nullptr);

  // 5. Default ConfigData + missing Config.dat fallback
  const auto def_cfg = cs::core::default_config_data();
  CHECK(def_cfg.display_mode == cs::core::DisplayMode::Fullscreen16);
  CHECK(def_cfg.magnification() == 2);
  CHECK(!cs::core::load_config_data(assets_dir / "nonexistent_Config.dat")
             .has_value());

  // 6. Profile.dat 1540-byte round-trip
  cs::formats::ProfileData p_in;
  p_in.stage = 12;
  p_in.music = 21;
  p_in.x = 15 * 8192;
  p_in.y = 9 * 8192;
  p_in.max_life = 15;
  p_in.life = 12;
  p_in.arms[0].code = 2;
  p_in.arms[0].level = 2;
  p_in.items[0] = 2;
  p_in.permit_stage[0] = {1, 6001};
  p_in.flags[430u >> 3u] |= static_cast<std::uint8_t>(1u << (430u & 7u));

  const auto tmp_path =
      std::filesystem::temp_directory_path() / "cavestory_test_profile.dat";
  std::error_code ec;
  std::filesystem::remove(tmp_path, ec);
  CHECK(cs::formats::save_profile(tmp_path, p_in));
  CHECK(cs::formats::profile_exists(tmp_path));
  CHECK(std::filesystem::file_size(tmp_path, ec) == cs::formats::kProfileSize);

  const auto p_out = cs::formats::load_profile(tmp_path);
  std::filesystem::remove(tmp_path, ec);
  CHECK(p_out.has_value());
  CHECK(p_out->stage == 12 && p_out->music == 21);
  CHECK(p_out->x == 15 * 8192 && p_out->y == 9 * 8192);
  CHECK(p_out->life == 12 && p_out->max_life == 15);
  CHECK(p_out->arms[0].code == 2 && p_out->arms[0].level == 2);
  CHECK(p_out->items[0] == 2);
  CHECK(p_out->permit_stage[0].index == 1 &&
        p_out->permit_stage[0].event == 6001);
  CHECK(((p_out->flags[430u >> 3u] >> (430u & 7u)) & 1u) == 1u);

  std::cout << "test_formats: PASSED\n";
  return 0;
}

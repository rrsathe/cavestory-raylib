#pragma once

#include "core/game_mode.hpp"
#include "sim/world.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>

namespace cs::render {

class StageScene {
 public:
  StageScene();
  ~StageScene();

  StageScene(const StageScene&) = delete;
  StageScene& operator=(const StageScene&) = delete;

  bool init_persistent_textures(const std::filesystem::path& data_dir);
  bool sync_stage_textures(const std::filesystem::path& data_dir,
                           const sim::World& world);
  void unload_textures();

  void draw_title(const core::GameStateMachine& gsm) const;
  void draw(const sim::World& world, int internal_w, int internal_h,
            int fps) const;

 private:
  void put_number4(int x, int y, int value, bool b_zero = false) const;
  void draw_hud(const sim::World& world, int internal_w, int fps) const;
  void draw_textbox(const sim::TscTextboxState& tb) const;
  void draw_camp(const sim::World& world) const;
  void draw_minimap(const sim::World& world) const;
  void draw_stage_select(const sim::World& world) const;

  struct GpuTextures;
  std::unique_ptr<GpuTextures> gpu_;
  std::uint64_t loaded_generation_ = 0;
};

}  // namespace cs::render

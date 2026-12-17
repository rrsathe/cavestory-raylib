#pragma once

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
    bool sync_stage_textures(const std::filesystem::path& data_dir, const sim::World& world);
    void unload_textures();

    void draw(const sim::World& world, int internal_w, int internal_h, int fps) const;

private:
    struct GpuTextures;
    std::unique_ptr<GpuTextures> gpu_;
    std::uint64_t loaded_generation_ = 0;
};

} // namespace cs::render

#pragma once

#include "core/input.hpp"
#include "formats/pbm.hpp"
#include "formats/stage_data.hpp"
#include "formats/tsc.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

namespace cs::render {

// Verified fixed-point constants from SetFrameMyChar (0x40F130) & PutStage_Back (0x413AF0).
inline constexpr std::int32_t kSubpixelScale = 512;       // 0x200 subpixels / pixel
inline constexpr std::int32_t kTileSubpixels = 16 * 512;  // 1 << 13 (8192)

class StageScene {
public:
    StageScene();
    ~StageScene();

    StageScene(const StageScene&) = delete;
    StageScene& operator=(const StageScene&) = delete;

    bool load(const std::filesystem::path& data_dir,
              const formats::StageTableEntry& stage,
              int stage_id,
              const formats::NpcTable& npc_table);

    /// Uploads decoded PbmImages to raylib GPU textures (requires active window/GL context).
    bool upload_textures();
    void unload_textures();

    void update_preview(std::uint32_t held_keys, const core::ActionBindings& bindings);
    void draw(int internal_w, int internal_h, int fps) const;

    [[nodiscard]] const formats::StageTableEntry& stage() const noexcept { return stage_; }
    [[nodiscard]] const formats::PxmMap& map() const noexcept { return map_; }
    [[nodiscard]] const formats::PxeFile& entities() const noexcept { return pxe_; }
    [[nodiscard]] const formats::TscScript& script() const noexcept { return tsc_; }
    [[nodiscard]] std::int32_t frame_x() const noexcept { return frame_x_; }
    [[nodiscard]] std::int32_t frame_y() const noexcept { return frame_y_; }

private:
    void clamp_camera() noexcept;

    struct GpuTextures;
    std::unique_ptr<GpuTextures> gpu_;

    int stage_id_ = 0;
    formats::StageTableEntry stage_{};
    formats::PxmMap map_{};
    formats::PxaAttributes pxa_{};
    formats::PxeFile pxe_{};
    formats::TscScript tsc_{};
    const formats::NpcTable* npc_table_ = nullptr;

    formats::PbmImage img_tileset_{};
    formats::PbmImage img_background_{};
    formats::PbmImage img_mychar_{};
    formats::PbmImage img_npc_sym_{};
    formats::PbmImage img_npc_stage_{};
    bool has_background_ = false;
    bool has_npc_stage_ = false;

    std::int32_t player_x_ = 0;
    std::int32_t player_y_ = 0;
    int player_dir_ = 2; // 0 = Left, 2 = Right
    std::int32_t frame_x_ = 0;
    std::int32_t frame_y_ = 0;
};

} // namespace cs::render

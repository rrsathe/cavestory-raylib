#include "render/stage_scene.hpp"

#include <raylib.h>

#include <algorithm>
#include <cstdio>

namespace cs::render {
namespace {

Texture2D upload_pbm_texture(const formats::PbmImage& pbm) {
    if (pbm.width <= 0 || pbm.height <= 0 || pbm.rgba.empty()) {
        return Texture2D{};
    }
    Image img{};
    img.data = const_cast<std::uint8_t*>(pbm.rgba.data());
    img.width = pbm.width;
    img.height = pbm.height;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    return tex;
}

} // namespace

struct StageScene::GpuTextures {
    Texture2D tileset{};
    Texture2D background{};
    Texture2D mychar{};
    Texture2D npc_sym{};
    Texture2D npc_stage{};
    bool uploaded = false;
};

StageScene::StageScene() : gpu_(std::make_unique<GpuTextures>()) {}

StageScene::~StageScene() {
    unload_textures();
}

bool StageScene::load(const std::filesystem::path& data_dir,
                      const formats::StageTableEntry& stage,
                      int stage_id,
                      const formats::NpcTable& npc_table) {
    stage_ = stage;
    stage_id_ = stage_id;
    npc_table_ = &npc_table;

    const std::filesystem::path stage_dir = data_dir / "Stage";
    if (!formats::load_pxm(stage_dir / (stage.map + ".pxm"), map_)) {
        return false;
    }
    if (!formats::load_pxa(stage_dir / (stage.parts + ".pxa"), pxa_)) {
        return false;
    }
    if (!formats::load_pxe(stage_dir / (stage.map + ".pxe"), pxe_)) {
        return false;
    }
    if (!formats::load_stage_tsc(data_dir, std::filesystem::path("Stage") / (stage.map + ".tsc"), tsc_)) {
        return false;
    }

    if (!formats::load_pbm(stage_dir / ("Prt" + stage.parts + ".pbm"), img_tileset_)) {
        return false;
    }
    if (!formats::load_pbm(data_dir / "MyChar.pbm", img_mychar_)) {
        return false;
    }
    if (!formats::load_pbm(data_dir / "Npc" / "NpcSym.pbm", img_npc_sym_)) {
        return false;
    }

    has_background_ = formats::load_pbm(data_dir / (stage.back + ".pbm"), img_background_, false);
    has_npc_stage_ = formats::load_pbm(data_dir / "Npc" / ("Npc" + stage.npc + ".pbm"), img_npc_stage_);

    // Verified spawn for Stage 13 (InitializeGame 0x41D550: TransferStage(13, 200, 10, 8)).
    if (stage_id_ == 13) {
        player_x_ = 10 * kTileSubpixels;
        player_y_ = 8 * kTileSubpixels;
    } else {
        player_x_ = (static_cast<std::int32_t>(map_.width) / 2) * kTileSubpixels;
        player_y_ = (static_cast<std::int32_t>(map_.height) / 2) * kTileSubpixels;
    }
    player_dir_ = 2;

    frame_x_ = player_x_ - 160 * kSubpixelScale;
    frame_y_ = player_y_ - 120 * kSubpixelScale;
    clamp_camera();
    return true;
}

bool StageScene::upload_textures() {
    if (gpu_->uploaded) {
        return true;
    }
    gpu_->tileset = upload_pbm_texture(img_tileset_);
    gpu_->mychar = upload_pbm_texture(img_mychar_);
    gpu_->npc_sym = upload_pbm_texture(img_npc_sym_);
    if (has_background_) {
        gpu_->background = upload_pbm_texture(img_background_);
    }
    if (has_npc_stage_) {
        gpu_->npc_stage = upload_pbm_texture(img_npc_stage_);
    }
    gpu_->uploaded = gpu_->tileset.id != 0 && gpu_->mychar.id != 0 && gpu_->npc_sym.id != 0;
    return gpu_->uploaded;
}

void StageScene::unload_textures() {
    if (!gpu_ || !gpu_->uploaded) {
        return;
    }
    if (gpu_->tileset.id != 0)    UnloadTexture(gpu_->tileset);
    if (gpu_->background.id != 0) UnloadTexture(gpu_->background);
    if (gpu_->mychar.id != 0)     UnloadTexture(gpu_->mychar);
    if (gpu_->npc_sym.id != 0)    UnloadTexture(gpu_->npc_sym);
    if (gpu_->npc_stage.id != 0)  UnloadTexture(gpu_->npc_stage);
    *gpu_ = GpuTextures{};
}

void StageScene::clamp_camera() noexcept {
    const std::int32_t max_x = ((static_cast<std::int32_t>(map_.width) - 1) * 16 - 320) * kSubpixelScale;
    const std::int32_t max_y = ((static_cast<std::int32_t>(map_.height) - 1) * 16 - 240) * kSubpixelScale;

    if (frame_x_ < 0) frame_x_ = 0;
    if (frame_y_ < 0) frame_y_ = 0;
    if (max_x > 0 && frame_x_ > max_x) frame_x_ = max_x;
    if (max_y > 0 && frame_y_ > max_y) frame_y_ = max_y;
    if (max_x <= 0) frame_x_ = 0;
    if (max_y <= 0) frame_y_ = 0;
}

void StageScene::update_preview(std::uint32_t held_keys, const core::ActionBindings& bindings) {
    constexpr std::int32_t kPreviewSpeed = 2 * kSubpixelScale;
    if ((held_keys & bindings.left) != 0) {
        player_x_ -= kPreviewSpeed;
        player_dir_ = 0;
    }
    if ((held_keys & bindings.right) != 0) {
        player_x_ += kPreviewSpeed;
        player_dir_ = 2;
    }
    if ((held_keys & bindings.up) != 0) {
        player_y_ -= kPreviewSpeed;
    }
    if ((held_keys & bindings.down) != 0) {
        player_y_ += kPreviewSpeed;
    }

    const std::int32_t target_x = player_x_ - 160 * kSubpixelScale;
    const std::int32_t target_y = player_y_ - 120 * kSubpixelScale;
    frame_x_ += (target_x - frame_x_) / 8;
    frame_y_ += (target_y - frame_y_) / 8;
    clamp_camera();
}

void StageScene::draw(int internal_w, int internal_h, int fps) const {
    const int cam_px_x = frame_x_ / kSubpixelScale;
    const int cam_px_y = frame_y_ / kSubpixelScale;

    // 1. Background (bkType == 4 is solid black; otherwise tiled background texture).
    if (stage_.bk_type != 4 && gpu_->background.id != 0) {
        const int bw = gpu_->background.width;
        const int bh = gpu_->background.height;
        const int start_x = -(cam_px_x / 2) % bw;
        const int start_y = -(cam_px_y / 2) % bh;
        for (int y = start_y - bh; y < internal_h; y += bh) {
            for (int x = start_x - bw; x < internal_w; x += bw) {
                DrawTexture(gpu_->background, x, y, WHITE);
            }
        }
    }

    const int tile_start_x = std::max(0, (cam_px_x + 8) / 16 - 1);
    const int tile_start_y = std::max(0, (cam_px_y + 8) / 16 - 1);
    const int tile_end_x = std::min(static_cast<int>(map_.width), tile_start_x + 22);
    const int tile_end_y = std::min(static_cast<int>(map_.height), tile_start_y + 17);

    // 2. Back tile layer (PutStage_Back 0x413AF0: attr < 0x20).
    for (int ty = tile_start_y; ty < tile_end_y; ++ty) {
        for (int tx = tile_start_x; tx < tile_end_x; ++tx) {
            const std::uint8_t attr = pxa_.attribute_at(map_, tx, ty);
            if (attr < 0x20) {
                const std::uint8_t tile = map_.tile_at(tx, ty);
                const Rectangle src{
                    static_cast<float>((tile % 16) * 16),
                    static_cast<float>((tile / 16) * 16),
                    16.0f,
                    16.0f
                };
                const Vector2 dst{
                    static_cast<float>(tx * 16 - 8 - cam_px_x),
                    static_cast<float>(ty * 16 - 8 - cam_px_y)
                };
                DrawTextureRec(gpu_->tileset, src, dst, WHITE);
            }
        }
    }

    // 3. Entities (PutNpChar 0x46F810 bounds + PutMyChar 0x415250).
    if (npc_table_ != nullptr) {
        for (const auto& ent : pxe_.entities) {
            if (ent.code_char <= 0 || static_cast<std::size_t>(ent.code_char) >= npc_table_->entries.size()) {
                continue;
            }
            const auto& info = npc_table_->entries[static_cast<std::size_t>(ent.code_char)];
            const int sx = (ent.x * 16 - info.view.front) - cam_px_x;
            const int sy = (ent.y * 16 - info.view.top) - cam_px_y;
            const int sw = std::max(8, static_cast<int>(info.view.front + info.view.back));
            const int sh = std::max(8, static_cast<int>(info.view.top + info.view.bottom));
            if (ent.code_char == 18 && gpu_->npc_sym.id != 0) {
                // Door entity (code 18) sprite in NpcSym.pbm (224, 16, 16, 24)
                DrawTextureRec(gpu_->npc_sym, Rectangle{224.0f, 16.0f, 16.0f, 24.0f},
                               Vector2{static_cast<float>(sx), static_cast<float>(sy)}, WHITE);
            } else {
                DrawRectangleLines(sx, sy, sw, sh, Color{255, 220, 64, 200});
            }
        }
    }

    // Quote sprite (PutMyChar 0x415250: 16x16 at (0,0) left or (0,16) right, view=(8,8)).
    {
        const Rectangle my_src{0.0f, player_dir_ == 0 ? 0.0f : 16.0f, 16.0f, 16.0f};
        const Vector2 my_dst{
            static_cast<float>((player_x_ / kSubpixelScale - 8) - cam_px_x),
            static_cast<float>((player_y_ / kSubpixelScale - 8) - cam_px_y)
        };
        DrawTextureRec(gpu_->mychar, my_src, my_dst, WHITE);
    }

    // 4. Front tile layer (PutStage_Front 0x413C60: 0x40 <= attr < 0x80, plus attr==0x43 snack).
    for (int ty = tile_start_y; ty < tile_end_y; ++ty) {
        for (int tx = tile_start_x; tx < tile_end_x; ++tx) {
            const std::uint8_t attr = pxa_.attribute_at(map_, tx, ty);
            if (attr >= 0x40 && attr < 0x80) {
                const std::uint8_t tile = map_.tile_at(tx, ty);
                const Rectangle src{
                    static_cast<float>((tile % 16) * 16),
                    static_cast<float>((tile / 16) * 16),
                    16.0f,
                    16.0f
                };
                const Vector2 dst{
                    static_cast<float>(tx * 16 - 8 - cam_px_x),
                    static_cast<float>(ty * 16 - 8 - cam_px_y)
                };
                DrawTextureRec(gpu_->tileset, src, dst, WHITE);
                if (attr == 0x43 && gpu_->npc_sym.id != 0) {
                    DrawTextureRec(gpu_->npc_sym, Rectangle{256.0f, 48.0f, 16.0f, 16.0f}, dst, WHITE);
                }
            }
        }
    }

    // 5. Minimal Milestone 1 HUD.
    char hud[128];
    std::snprintf(hud, sizeof(hud), "Stage %d: %s (%ux%u) | %d FPS",
                  stage_id_, stage_.name.c_str(),
                  static_cast<unsigned>(map_.width), static_cast<unsigned>(map_.height), fps);
    DrawRectangle(0, 0, internal_w, 14, Color{0, 0, 0, 160});
    DrawText(hud, 4, 2, 10, RAYWHITE);
}

} // namespace cs::render

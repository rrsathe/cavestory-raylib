#include "render/stage_scene.hpp"

#include "formats/pbm.hpp"

#include <raylib.h>

#include <algorithm>
#include <cstdio>

namespace cs::render {
namespace {

Texture2D load_pbm_texture(const std::filesystem::path& path, bool apply_colorkey = true) {
    formats::PbmImage pbm;
    if (!formats::load_pbm(path, pbm, apply_colorkey)) {
        return Texture2D{};
    }
    Image img{};
    img.data = pbm.rgba.data();
    img.width = pbm.width;
    img.height = pbm.height;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    return tex;
}

void unload_if_valid(Texture2D& tex) {
    if (tex.id != 0) {
        UnloadTexture(tex);
        tex = Texture2D{};
    }
}

} // namespace

struct StageScene::GpuTextures {
    Texture2D mychar{};
    Texture2D bullet{};
    Texture2D arms{};
    Texture2D npc_sym{};
    Texture2D npc_regu{};
    Texture2D textbox{};
    Texture2D face{};

    Texture2D tileset{};
    Texture2D background{};
    Texture2D npc_stage{};
    bool persistent_loaded = false;
};

StageScene::StageScene() : gpu_(std::make_unique<GpuTextures>()) {}

StageScene::~StageScene() {
    unload_textures();
}

bool StageScene::init_persistent_textures(const std::filesystem::path& data_dir) {
    if (gpu_->persistent_loaded) {
        return true;
    }
    gpu_->mychar = load_pbm_texture(data_dir / "MyChar.pbm");
    gpu_->bullet = load_pbm_texture(data_dir / "Bullet.pbm");
    gpu_->arms = load_pbm_texture(data_dir / "Arms.pbm");
    gpu_->npc_sym = load_pbm_texture(data_dir / "Npc" / "NpcSym.pbm");
    gpu_->npc_regu = load_pbm_texture(data_dir / "Npc" / "NpcRegu.pbm");
    gpu_->textbox = load_pbm_texture(data_dir / "TextBox.pbm");
    gpu_->face = load_pbm_texture(data_dir / "Face.pbm");

    gpu_->persistent_loaded =
        gpu_->mychar.id != 0 && gpu_->bullet.id != 0 &&
        gpu_->npc_sym.id != 0 && gpu_->textbox.id != 0;
    return gpu_->persistent_loaded;
}

bool StageScene::sync_stage_textures(const std::filesystem::path& data_dir, const sim::World& world) {
    if (loaded_generation_ == world.stage_generation() && gpu_->tileset.id != 0) {
        return true;
    }
    unload_if_valid(gpu_->tileset);
    unload_if_valid(gpu_->background);
    unload_if_valid(gpu_->npc_stage);

    const auto& st = world.stage();
    gpu_->tileset = load_pbm_texture(data_dir / "Stage" / ("Prt" + st.parts + ".pbm"));
    gpu_->background = load_pbm_texture(data_dir / (st.back + ".pbm"), false);
    gpu_->npc_stage = load_pbm_texture(data_dir / "Npc" / ("Npc" + st.npc + ".pbm"));
    loaded_generation_ = world.stage_generation();
    return gpu_->tileset.id != 0;
}

void StageScene::unload_textures() {
    if (!gpu_) {
        return;
    }
    unload_if_valid(gpu_->mychar);
    unload_if_valid(gpu_->bullet);
    unload_if_valid(gpu_->arms);
    unload_if_valid(gpu_->npc_sym);
    unload_if_valid(gpu_->npc_regu);
    unload_if_valid(gpu_->textbox);
    unload_if_valid(gpu_->face);
    unload_if_valid(gpu_->tileset);
    unload_if_valid(gpu_->background);
    unload_if_valid(gpu_->npc_stage);
    gpu_->persistent_loaded = false;
    loaded_generation_ = 0;
}

void StageScene::draw(const sim::World& world, int internal_w, int internal_h, int fps) const {
    const int cam_px_x = world.frame_x() / sim::kSubpixel;
    const int cam_px_y = world.frame_y() / sim::kSubpixel;
    const auto& map = world.map();
    const auto& pxa = world.pxa();

    // 1. Background
    if (world.stage().bk_type != 4 && gpu_->background.id != 0) {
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
    const int tile_end_x = std::min(static_cast<int>(map.width), tile_start_x + 22);
    const int tile_end_y = std::min(static_cast<int>(map.height), tile_start_y + 17);

    // 2. Back tile layer (PutStage_Back 0x413AF0: attr < 0x20).
    for (int ty = tile_start_y; ty < tile_end_y; ++ty) {
        for (int tx = tile_start_x; tx < tile_end_x; ++tx) {
            const std::uint8_t attr = pxa.attribute_at(map, tx, ty);
            if (attr < 0x20) {
                const std::uint8_t tile = map.tile_at(tx, ty);
                const Rectangle src{
                    static_cast<float>((tile % 16) * 16),
                    static_cast<float>((tile / 16) * 16),
                    16.0f, 16.0f
                };
                const Vector2 dst{
                    static_cast<float>(tx * 16 - 8 - cam_px_x),
                    static_cast<float>(ty * 16 - 8 - cam_px_y)
                };
                DrawTextureRec(gpu_->tileset, src, dst, WHITE);
            }
        }
    }

    // 3. NPCs (PutNpChar 0x46F810)
    for (const auto& npc : world.npcs().npcs()) {
        if ((npc.cond & sim::NpcCond::kAlive) == 0 || npc.src_w <= 0 || npc.src_h <= 0) {
            continue;
        }
        const Texture2D* tex = &gpu_->npc_sym;
        if (npc.surf == 21 && gpu_->npc_stage.id != 0) {
            tex = &gpu_->npc_stage;
        } else if (npc.surf == 23 && gpu_->npc_regu.id != 0) {
            tex = &gpu_->npc_regu;
        } else if (npc.surf == 16 && gpu_->mychar.id != 0) {
            tex = &gpu_->mychar;
        }
        if (tex->id == 0) {
            continue;
        }
        const int view_x = (npc.direct == 0) ? npc.view.front : npc.view.back;
        const int sx = (npc.x - view_x) / sim::kSubpixel - cam_px_x;
        const int sy = (npc.y - npc.view.top) / sim::kSubpixel - cam_px_y;
        const Rectangle src{
            static_cast<float>(npc.src_x),
            static_cast<float>(npc.src_y),
            static_cast<float>(npc.src_w),
            static_cast<float>(npc.src_h)
        };
        DrawTextureRec(*tex, src, Vector2{static_cast<float>(sx), static_cast<float>(sy)}, WHITE);
    }

    // 4. Bullets (Bullet.pbm)
    if (gpu_->bullet.id != 0) {
        for (const auto& b : world.weapons().bullets()) {
            if (!b.active) {
                continue;
            }
            const int sx = (b.x / sim::kSubpixel - 8) - cam_px_x;
            const int sy = (b.y / sim::kSubpixel - 8) - cam_px_y;
            const Rectangle src{
                static_cast<float>(b.src_x),
                static_cast<float>(b.src_y),
                static_cast<float>(b.src_w),
                static_cast<float>(b.src_h)
            };
            DrawTextureRec(gpu_->bullet, src, Vector2{static_cast<float>(sx), static_cast<float>(sy)}, WHITE);
        }
    }

    // 5. Player (PutMyChar 0x415250)
    const auto& p = world.player();
    if ((p.cond & sim::PlayerCond::kAlive) != 0 &&
        (p.cond & sim::PlayerCond::kHidden) == 0 &&
        ((p.shock / 2) & 1) == 0) {
        const int px = (p.x - p.view.front) / sim::kSubpixel - cam_px_x;
        const int py = (p.y - p.view.top) / sim::kSubpixel - cam_px_y;
        const Rectangle psrc{
            static_cast<float>(p.src_x),
            static_cast<float>(p.src_y),
            static_cast<float>(p.src_w),
            static_cast<float>(p.src_h)
        };
        DrawTextureRec(gpu_->mychar, psrc, Vector2{static_cast<float>(px), static_cast<float>(py)}, WHITE);
    }

    // 6. Front tile layer (PutStage_Front 0x413C60)
    for (int ty = tile_start_y; ty < tile_end_y; ++ty) {
        for (int tx = tile_start_x; tx < tile_end_x; ++tx) {
            const std::uint8_t attr = pxa.attribute_at(map, tx, ty);
            if (attr >= 0x40 && attr < 0x80) {
                const std::uint8_t tile = map.tile_at(tx, ty);
                const Rectangle src{
                    static_cast<float>((tile % 16) * 16),
                    static_cast<float>((tile / 16) * 16),
                    16.0f, 16.0f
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

    // 7. HUD (HP + current weapon + stage banner)
    {
        char hud[96];
        const auto* w = world.weapons().current_weapon();
        if (w) {
            std::snprintf(hud, sizeof(hud), "HP %d/%d  WPN %d Lv%d (%d) | %d FPS",
                          p.life, p.max_life, w->code, w->level, w->exp, fps);
        } else {
            std::snprintf(hud, sizeof(hud), "HP %d/%d | %d FPS", p.life, p.max_life, fps);
        }
        DrawRectangle(8, 8, 176, 14, Color{0, 0, 0, 160});
        DrawText(hud, 12, 10, 10, RAYWHITE);

        if (world.stage_name_timer() > 0) {
            const int tw = MeasureText(world.stage().name.c_str(), 10);
            DrawRectangle((internal_w - tw) / 2 - 6, 48, tw + 12, 16, Color{0, 0, 0, 180});
            DrawText(world.stage().name.c_str(), (internal_w - tw) / 2, 51, 10, RAYWHITE);
        }
    }

    // 8. Textbox (PutTextScript 0x421F10)
    const auto& tb = world.tsc_vm().textbox();
    if (tb.visible) {
        const int box_y = tb.top_box ? 22 : 174;
        if (tb.frame_visible && gpu_->textbox.id != 0) {
            DrawTextureRec(gpu_->textbox, Rectangle{0.0f, 0.0f, 244.0f, 8.0f},
                           Vector2{38.0f, static_cast<float>(box_y - 10)}, WHITE);
            for (int row = 1; row < 7; ++row) {
                DrawTextureRec(gpu_->textbox, Rectangle{0.0f, 8.0f, 244.0f, 8.0f},
                               Vector2{38.0f, static_cast<float>(box_y - 10 + row * 8)}, WHITE);
            }
            DrawTextureRec(gpu_->textbox, Rectangle{0.0f, 16.0f, 244.0f, 8.0f},
                           Vector2{38.0f, static_cast<float>(box_y - 10 + 56)}, WHITE);
        }

        if (tb.face_id != 0 && gpu_->face.id != 0) {
            const int fx = (tb.face_id % 6) * 48;
            const int fy = (tb.face_id / 6) * 48;
            DrawTextureRec(gpu_->face,
                           Rectangle{static_cast<float>(fx), static_cast<float>(fy), 48.0f, 48.0f},
                           Vector2{static_cast<float>(tb.face_x / sim::kSubpixel), static_cast<float>(box_y - 3)},
                           WHITE);
        }

        const int text_x = (tb.face_id == 0) ? 52 : 108;
        for (int line = 0; line < 3; ++line) {
            if (!tb.lines[static_cast<std::size_t>(line)].empty()) {
                DrawText(tb.lines[static_cast<std::size_t>(line)].c_str(),
                         text_x, box_y + line * 16, 10, RAYWHITE);
            }
        }

        if (tb.yes_no_active && gpu_->textbox.id != 0) {
            DrawTextureRec(gpu_->textbox, Rectangle{152.0f, 48.0f, 92.0f, 32.0f},
                           Vector2{216.0f, 144.0f}, WHITE);
            DrawTextureRec(gpu_->textbox, Rectangle{112.0f, 88.0f, 16.0f, 16.0f},
                           Vector2{static_cast<float>(tb.yes_no_cursor * 41 + 211), 154.0f}, WHITE);
        }
    }

    // 9. Fade overlay (0..16 ticks)
    if (world.fade_alpha_ticks() > 0) {
        const auto alpha = static_cast<unsigned char>(std::clamp(world.fade_alpha_ticks() * 16, 0, 255));
        DrawRectangle(0, 0, internal_w, internal_h, Color{0, 0, 0, alpha});
    }
}

} // namespace cs::render

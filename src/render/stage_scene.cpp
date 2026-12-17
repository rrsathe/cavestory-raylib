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
    Texture2D title{};
    Texture2D mychar{};
    Texture2D bullet{};
    Texture2D arms{};
    Texture2D arms_image{};
    Texture2D item_image{};
    Texture2D stage_image{};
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
    gpu_->title = load_pbm_texture(data_dir / "Title.pbm");
    gpu_->mychar = load_pbm_texture(data_dir / "MyChar.pbm");
    gpu_->bullet = load_pbm_texture(data_dir / "Bullet.pbm");
    gpu_->arms = load_pbm_texture(data_dir / "Arms.pbm");
    gpu_->arms_image = load_pbm_texture(data_dir / "ArmsImage.pbm");
    gpu_->item_image = load_pbm_texture(data_dir / "ItemImage.pbm");
    gpu_->stage_image = load_pbm_texture(data_dir / "StageImage.pbm");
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
    unload_if_valid(gpu_->title);
    unload_if_valid(gpu_->mychar);
    unload_if_valid(gpu_->bullet);
    unload_if_valid(gpu_->arms);
    unload_if_valid(gpu_->arms_image);
    unload_if_valid(gpu_->item_image);
    unload_if_valid(gpu_->stage_image);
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

void StageScene::put_number4(int x, int y, int value, bool b_zero) const {
    if (gpu_->textbox.id == 0) {
        return;
    }
    const int clamped = std::clamp(value, 0, 9999);
    constexpr int tbl[4] = {1000, 100, 10, 1};
    bool started = false;
    for (int i = 0; i < 4; ++i) {
        int digit = (clamped / tbl[i]) % 10;
        if (digit != 0 || started || b_zero || i == 3) {
            started = true;
            DrawTextureRec(gpu_->textbox,
                           Rectangle{static_cast<float>(digit * 8), 56.0f, 8.0f, 8.0f},
                           Vector2{static_cast<float>(x + i * 8), static_cast<float>(y)},
                           WHITE);
        }
    }
}

void StageScene::draw_title(const core::GameStateMachine& gsm) const {
    ClearBackground(Color{0x20, 0x20, 0x20, 0xFF});
    if (gpu_->title.id != 0) {
        // Title logo (0,0,144,40) at (88,40)
        DrawTextureRec(gpu_->title, Rectangle{0.0f, 0.0f, 144.0f, 40.0f}, Vector2{88.0f, 40.0f}, WHITE);
        // New (144,0,48,16) at (136,128)
        DrawTextureRec(gpu_->title, Rectangle{144.0f, 0.0f, 48.0f, 16.0f}, Vector2{136.0f, 128.0f}, WHITE);
        // Load (144,16,48,16) at (136,148)
        DrawTextureRec(gpu_->title, Rectangle{144.0f, 16.0f, 48.0f, 16.0f}, Vector2{136.0f, 148.0f}, WHITE);
    }
    if (gpu_->textbox.id != 0) {
        // 2004.12 Studio Pixel (0,0,160,16) at (80,192) -> wait: in 0x40F9B0 it's surface 1 (PIXEL) at (80,192)
        DrawText("2004.12  Studio Pixel", 98, 196, 10, LIGHTGRAY);
    }
    if (gpu_->mychar.id != 0) {
        constexpr int walk_frames[4] = {0, 16, 0, 32};
        const int fx = walk_frames[(gsm.mode_ticks() / 10) % 4];
        const float cy = (gsm.title_cursor() == 0) ? 127.0f : 147.0f;
        DrawTextureRec(gpu_->mychar,
                       Rectangle{static_cast<float>(fx), 16.0f, 16.0f, 16.0f},
                       Vector2{116.0f, cy},
                       WHITE);
    }
}

void StageScene::draw_hud(const sim::World& world, int internal_w, int /*fps*/) const {
    const auto& p = world.player();
    const auto& slots = world.weapons().slots();
    const int selected = static_cast<int>(world.weapons().selected_slot());
    int weapon_count = 0;
    while (weapon_count < static_cast<int>(sim::WeaponSystem::kMaxWeapons) &&
           slots[static_cast<std::size_t>(weapon_count)].code != 0) {
        ++weapon_count;
    }

    // Weapon icon carousel (0x41A0B0)
    if (gpu_->arms_image.id != 0 && weapon_count > 0) {
        for (int a = 0; a < weapon_count; ++a) {
            int x = (a - selected) * 16 + 16;
            if (x < 8) {
                x += 48 + weapon_count * 16;
            } else if (x > 23) {
                x += 48;
            }
            if (x >= (weapon_count - 1) * 16 + 72) {
                x -= weapon_count * 16 + 48;
            }
            if (x < 72 && x > 23) {
                x -= 48;
            }
            const int code = slots[static_cast<std::size_t>(a)].code;
            DrawTextureRec(gpu_->arms_image,
                           Rectangle{static_cast<float>(code * 16), 0.0f, 16.0f, 16.0f},
                           Vector2{static_cast<float>(x), 16.0f},
                           WHITE);
        }
    }

    // Current weapon ammo, Lv, EXP (0x419D10)
    const auto* w = world.weapons().current_weapon();
    if (gpu_->textbox.id != 0 && ((p.shock / 2) & 1) == 0) {
        if (w != nullptr && w->max_ammo > 0) {
            put_number4(48, 16, w->ammo);
            put_number4(48, 24, w->max_ammo);
        } else {
            DrawTextureRec(gpu_->textbox, Rectangle{80.0f, 48.0f, 16.0f, 8.0f}, Vector2{64.0f, 16.0f}, WHITE);
            DrawTextureRec(gpu_->textbox, Rectangle{80.0f, 48.0f, 16.0f, 8.0f}, Vector2{64.0f, 24.0f}, WHITE);
        }
        // '/' separator
        DrawTextureRec(gpu_->textbox, Rectangle{72.0f, 48.0f, 8.0f, 8.0f}, Vector2{48.0f, 24.0f}, WHITE);
        // 'Lv'
        DrawTextureRec(gpu_->textbox, Rectangle{80.0f, 80.0f, 16.0f, 8.0f}, Vector2{16.0f, 32.0f}, WHITE);
        put_number4(8, 32, (w != nullptr) ? w->level : 1);

        // EXP bar
        DrawTextureRec(gpu_->textbox, Rectangle{0.0f, 72.0f, 40.0f, 8.0f}, Vector2{40.0f, 32.0f}, WHITE);
        if (w != nullptr) {
            const int max_exp = world.weapons().exp_for_next_level(w->code, w->level);
            if (w->level == 3 && w->exp >= max_exp) {
                DrawTextureRec(gpu_->textbox, Rectangle{40.0f, 72.0f, 40.0f, 8.0f}, Vector2{40.0f, 32.0f}, WHITE);
            } else if (max_exp > 0) {
                const int bar_w = std::clamp((w->exp * 40) / max_exp, 0, 40);
                DrawTextureRec(gpu_->textbox,
                               Rectangle{0.0f, 80.0f, static_cast<float>(bar_w), 8.0f},
                               Vector2{40.0f, 32.0f},
                               WHITE);
            }
        }
    }

    // Player HP bar (0x41A1D0)
    if (gpu_->textbox.id != 0 && ((p.shock / 2) & 1) == 0 && p.max_life > 0) {
        DrawTextureRec(gpu_->textbox, Rectangle{0.0f, 40.0f, 64.0f, 8.0f}, Vector2{16.0f, 40.0f}, WHITE);
        const int br_w = std::clamp((p.life_br * 40) / p.max_life - 1, 0, 40);
        const int hp_w = std::clamp((p.life * 40) / p.max_life - 1, 0, 40);
        DrawTextureRec(gpu_->textbox,
                       Rectangle{0.0f, 32.0f, static_cast<float>(br_w), 8.0f},
                       Vector2{40.0f, 40.0f},
                       WHITE);
        DrawTextureRec(gpu_->textbox,
                       Rectangle{0.0f, 24.0f, static_cast<float>(hp_w), 8.0f},
                       Vector2{40.0f, 40.0f},
                       WHITE);
        put_number4(8, 40, p.life_br);
    }

    // Underwater AIR counter (0x41A350)
    if (gpu_->textbox.id != 0 && (p.equip & 0x10u) == 0 && p.air_get != 0) {
        const bool flash_air = (p.air % 30) <= 10;
        DrawTextureRec(gpu_->textbox,
                       Rectangle{112.0f, flash_air ? 80.0f : 72.0f, 32.0f, 8.0f},
                       Vector2{112.0f, 72.0f},
                       WHITE);
        if ((p.air_get % 6) < 4) {
            put_number4(144, 72, p.air / 10);
        }
    }

    // Stage name banner (<MNA)
    if (world.stage_name_timer() > 0) {
        const int tw = MeasureText(world.stage().name.c_str(), 10);
        DrawRectangle((internal_w - tw) / 2 - 6, 48, tw + 12, 16, Color{0, 0, 0, 180});
        DrawText(world.stage().name.c_str(), (internal_w - tw) / 2, 51, 10, RAYWHITE);
    }
}

void StageScene::draw_textbox(const sim::TscTextboxState& tb) const {
    if (!tb.visible) {
        return;
    }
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

void StageScene::draw_camp(const sim::World& world) const {
    const auto& ov = world.overlay();
    if (gpu_->textbox.id != 0) {
        DrawTextureRec(gpu_->textbox, Rectangle{0.0f, 0.0f, 244.0f, 8.0f}, Vector2{38.0f, 8.0f}, WHITE);
        for (int i = 1; i < 18; ++i) {
            DrawTextureRec(gpu_->textbox, Rectangle{0.0f, 8.0f, 244.0f, 8.0f},
                           Vector2{38.0f, static_cast<float>(i * 8 + 8)}, WHITE);
        }
        DrawTextureRec(gpu_->textbox, Rectangle{0.0f, 16.0f, 244.0f, 8.0f},
                       Vector2{38.0f, 152.0f}, WHITE);
        // ARMS / ITEM headers
        DrawTextureRec(gpu_->textbox, Rectangle{80.0f, 48.0f, 64.0f, 8.0f},
                       Vector2{48.0f, static_cast<float>(ov.camp_scroll_y)}, WHITE);
        DrawTextureRec(gpu_->textbox, Rectangle{80.0f, 56.0f, 64.0f, 8.0f},
                       Vector2{48.0f, static_cast<float>(ov.camp_scroll_y + 52)}, WHITE);
    }

    // Weapons cursor & slots
    const int flash_on = (ov.camp_flash >> 1) % 2;
    if (gpu_->textbox.id != 0) {
        const float cx = static_cast<float>(ov.camp_cursor_arms * 40 + 48);
        DrawTextureRec(gpu_->textbox,
                       Rectangle{static_cast<float>((!ov.camp_focus_items ? flash_on : 1) * 40), 88.0f, 40.0f, 40.0f},
                       Vector2{cx, 24.0f}, WHITE);
    }

    const auto& slots = world.weapons().slots();
    for (int i = 0; i < static_cast<int>(sim::WeaponSystem::kMaxWeapons); ++i) {
        const auto& s = slots[static_cast<std::size_t>(i)];
        if (s.code == 0) {
            break;
        }
        if (gpu_->arms_image.id != 0) {
            DrawTextureRec(gpu_->arms_image,
                           Rectangle{static_cast<float>(s.code * 16), 0.0f, 16.0f, 16.0f},
                           Vector2{static_cast<float>(i * 40 + 48), 24.0f}, WHITE);
        }
        put_number4(i * 40 + 48, 40, s.level);
        if (s.max_ammo > 0) {
            put_number4(i * 40 + 48, 48, s.ammo);
            put_number4(i * 40 + 48, 56, s.max_ammo);
        }
    }

    // Item cursor & grid (6 cols)
    if (gpu_->textbox.id != 0) {
        const float ix = static_cast<float>((ov.camp_cursor_item % 6) * 32 + 48);
        const float iy = static_cast<float>((ov.camp_cursor_item / 6) * 16 + 76);
        DrawTextureRec(gpu_->textbox,
                       Rectangle{80.0f, static_cast<float>((ov.camp_focus_items ? flash_on : 1) * 16 + 88), 32.0f, 16.0f},
                       Vector2{ix, iy}, WHITE);
    }

    if (gpu_->item_image.id != 0) {
        const auto& items = world.items();
        for (int i = 0; i < static_cast<int>(sim::World::kMaxItems); ++i) {
            if (items[static_cast<std::size_t>(i)] == 0) {
                break;
            }
            const int code = items[static_cast<std::size_t>(i)];
            const int sx = (code % 8) * 32;
            const int sy = (code / 8) * 16;
            DrawTextureRec(gpu_->item_image,
                           Rectangle{static_cast<float>(sx), static_cast<float>(sy), 32.0f, 16.0f},
                           Vector2{static_cast<float>((i % 6) * 32 + 48), static_cast<float>((i / 6) * 16 + 76)},
                           WHITE);
        }
    }

    draw_textbox(world.overlay_tsc_vm().textbox());
}

void StageScene::draw_minimap(const sim::World& world) const {
    const auto& ov = world.overlay();
    const auto& map = world.map();
    const auto& pxa = world.pxa();
    const int w = std::max(1, static_cast<int>(map.width));
    const int h = std::max(1, static_cast<int>(map.height));

    const int cur_w = (w * ov.minimap_anim) / 8;
    const int cur_h = (h * ov.minimap_anim) / 8;
    const int left = 160 - cur_w / 2;
    const int top = 120 - cur_h / 2;

    DrawRectangle(left - 2, top - 2, cur_w + 4, cur_h + 4, Color{0, 0, 0, 220});
    if (ov.minimap_anim == 8 && !ov.minimap_opening && !ov.minimap_closing) {
        const int draw_h = std::min(h, ov.minimap_reveal_y);
        for (int ty = 0; ty < draw_h; ++ty) {
            for (int tx = 0; tx < w; ++tx) {
                const std::uint8_t attr = pxa.attribute_at(map, tx, ty);
                Color col{0x00, 0x38, 0x10, 0xFF};
                if (attr == 0) {
                    col = Color{0x00, 0x14, 0x00, 0xFF};
                } else if (attr == 0x01 || attr == 0x02 || attr == 0x40 || attr == 0x44 ||
                           (attr >= 0x50 && attr <= 0x57) || (attr >= 0x70 && attr <= 0x77) ||
                           (attr >= 0x80 && attr <= 0x83) || (attr >= 0xA0 && attr <= 0xA3)) {
                    col = Color{0x00, 0x90, 0x20, 0xFF};
                } else if (attr == 0x43 || attr == 0x63 || attr == 0x50 || attr == 0x70) {
                    col = Color{0x00, 0xD0, 0x40, 0xFF};
                } else {
                    col = Color{0x00, 0xF8, 0x80, 0xFF};
                }
                DrawPixel(left + tx, top + ty, col);
            }
        }

        if (((ov.minimap_blink >> 3) & 1) != 0) {
            const int px = (world.player().x / sim::kTileSubpixel);
            const int py = (world.player().y / sim::kTileSubpixel);
            if (px >= 0 && px < w && py >= 0 && py < h) {
                DrawPixel(left + px, top + py, WHITE);
            }
        }
    }
}

void StageScene::draw_stage_select(const sim::World& world) const {
    const auto& ov = world.overlay();
    DrawRectangle(0, 0, 320, 240, Color{0, 0, 0, 160});
    if (gpu_->textbox.id != 0) {
        DrawTextureRec(gpu_->textbox, Rectangle{80.0f, 64.0f, 64.0f, 8.0f},
                       Vector2{128.0f, static_cast<float>(ov.stage_select_scroll_y)}, WHITE);
    }

    int count = 0;
    const auto& permits = world.permit_stages();
    while (count < static_cast<int>(sim::World::kMaxPermitStages) &&
           permits[static_cast<std::size_t>(count)].index != 0) {
        ++count;
    }

    if (count > 0) {
        const int base_x = (320 - count * 40) / 2;
        if (gpu_->textbox.id != 0) {
            const int flash = (ov.stage_select_flash >> 1) % 2;
            DrawTextureRec(gpu_->textbox,
                           Rectangle{80.0f, static_cast<float>(flash * 16 + 88), 32.0f, 16.0f},
                           Vector2{static_cast<float>(base_x + ov.stage_select_cursor * 40), 64.0f},
                           WHITE);
        }
        if (gpu_->stage_image.id != 0) {
            for (int i = 0; i < count; ++i) {
                const int idx = permits[static_cast<std::size_t>(i)].index;
                const int sx = (idx % 8) * 32;
                const int sy = (idx / 8) * 16;
                DrawTextureRec(gpu_->stage_image,
                               Rectangle{static_cast<float>(sx), static_cast<float>(sy), 32.0f, 16.0f},
                               Vector2{static_cast<float>(base_x + i * 40), 64.0f},
                               WHITE);
            }
        }
    }

    draw_textbox(world.overlay_tsc_vm().textbox());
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

    // 7. HUD (0x419D10, 0x41A0B0, 0x41A1D0, 0x41A350)
    draw_hud(world, internal_w, fps);

    // 8. Textbox (PutTextScript 0x421F10)
    draw_textbox(world.tsc_vm().textbox());

    // 9. Overlays (Camp, MiniMap, StageSelect)
    if (world.overlay().mode == sim::OverlayMode::Camp) {
        draw_camp(world);
    } else if (world.overlay().mode == sim::OverlayMode::MiniMap) {
        draw_minimap(world);
    } else if (world.overlay().mode == sim::OverlayMode::StageSelect) {
        draw_stage_select(world);
    }

    // 10. Fade overlay (0..16 ticks)
    if (world.fade_alpha_ticks() > 0) {
        const auto alpha = static_cast<unsigned char>(std::clamp(world.fade_alpha_ticks() * 16, 0, 255));
        DrawRectangle(0, 0, internal_w, internal_h, Color{0, 0, 0, alpha});
    }
}

} // namespace cs::render

#include "sim/world.hpp"

#include "sim/map_collision.hpp"

#include <algorithm>

namespace cs::sim {

bool World::init(std::filesystem::path data_dir,
                 std::vector<formats::StageTableEntry> stage_table,
                 formats::NpcTable npc_table) {
    data_dir_ = std::move(data_dir);
    stage_table_ = std::move(stage_table);
    npc_table_ = std::move(npc_table);
    reset_new_game();
    return !stage_table_.empty() && !npc_table_.entries.empty();
}

void World::reset_new_game() {
    player_.init();
    weapons_.clear();
    npcs_.clear();
    tsc_vm_.reset();
    std::fill(flags_.begin(), flags_.end(), false);
    std::fill(skip_flags_.begin(), skip_flags_.end(), false);
    items_.fill(0);
    game_flags_ = 3;
    frame_wait_ = 16;
    focus_mode_ = 0;
    focus_event_ = 0;
    quake_ticks_ = 0;
    stage_name_timer_ = 0;
    fade_active_ = false;
    fade_in_ = false;
    fade_ticks_ = 0;
    last_bgm_ = 0;
    prev_bgm_ = 0;
    last_sfx_ = 0;
    tick_count_ = 0;
}

bool World::transfer_stage(int stage_id, int event_id, int tile_x, int tile_y) {
    if (stage_id < 0 || static_cast<std::size_t>(stage_id) >= stage_table_.size()) {
        return false;
    }

    const auto& st = stage_table_[static_cast<std::size_t>(stage_id)];
    const std::filesystem::path stage_dir = data_dir_ / "Stage";

    formats::PxmMap next_map;
    formats::PxaAttributes next_pxa;
    formats::PxeFile next_pxe;
    formats::TscScript next_tsc;

    if (!formats::load_pxm(stage_dir / (st.map + ".pxm"), next_map) ||
        !formats::load_pxa(stage_dir / (st.parts + ".pxa"), next_pxa) ||
        !formats::load_pxe(stage_dir / (st.map + ".pxe"), next_pxe) ||
        !formats::load_stage_tsc(data_dir_, std::filesystem::path("Stage") / (st.map + ".tsc"), next_tsc)) {
        return false;
    }

    stage_id_ = stage_id;
    current_stage_ = st;
    map_ = std::move(next_map);
    pxa_ = std::move(next_pxa);
    tsc_ = std::move(next_tsc);
    ++stage_generation_;

    player_.set_position(tile_x * kTileSubpixel, tile_y * kTileSubpixel);
    player_.xm = 0;
    player_.ym = 0;
    player_.reset_flags();

    npcs_.load_from_pxe(next_pxe, npc_table_, flags_);

    focus_mode_ = 0;
    frame_wait_ = 16;
    frame_x_ = player_.x - 160 * kSubpixel;
    frame_y_ = player_.y - 120 * kSubpixel;
    clamp_camera();

    tsc_vm_.reset();
    if (event_id > 0) {
        tsc_vm_.start_event(tsc_, event_id, *this);
    }
    return true;
}

void World::step(std::uint32_t held_keys,
                 std::uint32_t triggered_keys,
                 const core::ActionBindings& bindings) {
    if ((game_flags_ & 1u) != 0) {
        const bool allow_input = (game_flags_ & 2u) != 0;

        player_.act(allow_input, held_keys, triggered_keys, bindings, game_flags_);
        npcs_.act_all(player_, map_, pxa_, npc_table_);

        player_.reset_flags();
        hit_my_char_map(player_, map_, pxa_, held_keys, bindings);

        std::optional<int> npc_event;
        bool died = false;

        // Spike damage (HitMyCharMap sets kSpike 0x400 -> 10 damage, 0x419910).
        if ((player_.flag & TileFlag::kSpike) != 0 && (game_flags_ & 2u) != 0) {
            player_.damage(10, died);
            if (died) {
                tsc_vm_.start_event(tsc_, 40, *this);
            }
        }

        if (!died) {
            npcs_.hit_player(player_, weapons_, npc_event, died);
            if (died) {
                tsc_vm_.start_event(tsc_, 40, *this);
            } else if (npc_event && (game_flags_ & 4u) == 0) {
                tsc_vm_.start_event(tsc_, *npc_event, *this);
            }
        }

        if (allow_input) {
            if ((triggered_keys & bindings.arms_next) != 0) {
                weapons_.rotate_next();
            } else if ((triggered_keys & bindings.arms_prev) != 0) {
                weapons_.rotate_prev();
            }
            weapons_.try_shoot(player_, triggered_keys, bindings);
        }

        weapons_.update_bullets(map_, pxa_);

        std::optional<int> break_event;
        npcs_.hit_bullets(weapons_, npc_table_, break_event);
        if (break_event && (game_flags_ & 4u) == 0) {
            tsc_vm_.start_event(tsc_, *break_event, *this);
        }

        update_camera();
        player_.animate(allow_input, held_keys, bindings);
    }

    if (fade_active_) {
        if (fade_in_) {
            if (--fade_ticks_ <= 0) {
                fade_ticks_ = 0;
                fade_active_ = false;
            }
        } else {
            if (++fade_ticks_ >= 16) {
                fade_ticks_ = 16;
                fade_active_ = false;
            }
        }
    }

    if (stage_name_timer_ > 0) {
        --stage_name_timer_;
    }
    if (quake_ticks_ > 0) {
        --quake_ticks_;
    }

    if (const auto tra = tsc_vm_.step(tsc_, *this, held_keys, triggered_keys, bindings)) {
        transfer_stage(tra->stage_id, tra->event_id, tra->tile_x, tra->tile_y);
    }

    ++tick_count_;
}

void World::step_placeholder() {
    ++tick_count_;
}

void World::clamp_camera() noexcept {
    const std::int32_t max_x = ((static_cast<std::int32_t>(map_.width) - 1) * 16 - 320) * kSubpixel;
    const std::int32_t max_y = ((static_cast<std::int32_t>(map_.height) - 1) * 16 - 240) * kSubpixel;

    if (frame_x_ < 0) frame_x_ = 0;
    if (frame_y_ < 0) frame_y_ = 0;
    if (max_x > 0 && frame_x_ > max_x) frame_x_ = max_x;
    if (max_y > 0 && frame_y_ > max_y) frame_y_ = max_y;
    if (max_x <= 0) frame_x_ = 0;
    if (max_y <= 0) frame_y_ = 0;
}

void World::update_camera() noexcept {
    std::int32_t tgt_x = player_.tgt_x;
    std::int32_t tgt_y = player_.tgt_y;
    if (focus_mode_ == 1) {
        npcs_.find_position_by_event(focus_event_, tgt_x, tgt_y);
    }

    const std::int32_t wait = std::max(1, frame_wait_);
    frame_x_ += ((tgt_x - 160 * kSubpixel) - frame_x_) / wait;
    frame_y_ += ((tgt_y - 120 * kSubpixel) - frame_y_) / wait;
    clamp_camera();
}

void World::set_flag(int id, bool value) {
    if (id >= 0 && static_cast<std::size_t>(id) < flags_.size()) {
        flags_[static_cast<std::size_t>(id)] = value;
    }
}

bool World::get_flag(int id) const noexcept {
    if (id >= 0 && static_cast<std::size_t>(id) < flags_.size()) {
        return flags_[static_cast<std::size_t>(id)];
    }
    return false;
}

void World::set_skip_flag(int id, bool value) {
    if (id >= 0 && static_cast<std::size_t>(id) < skip_flags_.size()) {
        skip_flags_[static_cast<std::size_t>(id)] = value;
    }
}

bool World::get_skip_flag(int id) const noexcept {
    if (id >= 0 && static_cast<std::size_t>(id) < skip_flags_.size()) {
        return skip_flags_[static_cast<std::size_t>(id)];
    }
    return false;
}

void World::add_item(int code) {
    if (code == 0) return;
    for (int item : items_) {
        if (item == code) return;
    }
    for (int& item : items_) {
        if (item == 0) {
            item = code;
            return;
        }
    }
}

void World::remove_item(int code) {
    for (std::size_t i = 0; i < kMaxItems; ++i) {
        if (items_[i] == code) {
            for (std::size_t j = i; j + 1 < kMaxItems; ++j) {
                items_[j] = items_[j + 1];
            }
            items_.back() = 0;
            return;
        }
    }
}

bool World::has_item(int code) const noexcept {
    for (int item : items_) {
        if (item == code) return true;
    }
    return false;
}

void World::set_bgm(int id) noexcept {
    prev_bgm_ = last_bgm_;
    last_bgm_ = id;
}

void World::restore_bgm() noexcept {
    last_bgm_ = prev_bgm_;
}

void World::start_fade_out(int /*dir*/) noexcept {
    fade_active_ = true;
    fade_in_ = false;
    fade_ticks_ = 0;
}

void World::start_fade_in(int /*dir*/) noexcept {
    fade_active_ = true;
    fade_in_ = true;
    fade_ticks_ = 16;
}

void World::set_camera_focus_player(int wait) noexcept {
    focus_mode_ = 0;
    frame_wait_ = std::max(1, wait);
}

void World::set_camera_focus_npc(int event_id, int wait) noexcept {
    focus_mode_ = 1;
    focus_event_ = event_id;
    frame_wait_ = std::max(1, wait);
}

} // namespace cs::sim

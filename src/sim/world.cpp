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
    overlay_ = OverlayState{};
    overlay_vm_.reset();
    std::fill(flags_.begin(), flags_.end(), false);
    std::fill(skip_flags_.begin(), skip_flags_.end(), false);
    items_.fill(0);
    permit_stages_.fill(formats::ProfilePermitStage{});
    permit_mapping_.fill(0);
    select_item_ = 0;
    counter_ = 0;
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
    audio_queue_.clear();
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
    overlay_ = OverlayState{};
    overlay_vm_.reset();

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
    if (overlay_.mode == OverlayMode::Camp) {
        step_camp(held_keys, triggered_keys, bindings);
        ++tick_count_;
        return;
    }
    if (overlay_.mode == OverlayMode::MiniMap) {
        step_minimap(triggered_keys, bindings);
        ++tick_count_;
        return;
    }
    if (overlay_.mode == OverlayMode::StageSelect) {
        step_stage_select(held_keys, triggered_keys, bindings);
        ++tick_count_;
        return;
    }

    if ((game_flags_ & 1u) != 0) {
        const bool allow_input = (game_flags_ & 2u) != 0;

        if (allow_input) {
            if ((triggered_keys & bindings.item) != 0 && open_camp()) {
                ++tick_count_;
                return;
            }
            if ((triggered_keys & bindings.map) != 0 && open_minimap()) {
                ++tick_count_;
                return;
            }
        }

        const bool was_grounded = (player_.flag & TileFlag::kHitBottom) != 0;
        const std::int32_t prev_ym = player_.ym;
        player_.act(allow_input, held_keys, triggered_keys, bindings, game_flags_);
        if (allow_input && was_grounded && (triggered_keys & bindings.jump) != 0 && player_.ym < prev_ym) {
            set_last_sfx(15);
        }

        npcs_.act_all(player_, map_, pxa_, npc_table_);

        player_.reset_flags();
        hit_my_char_map(player_, map_, pxa_, held_keys, bindings);

        std::optional<int> npc_event;
        bool died = false;

        // Spike damage (HitMyCharMap sets kSpike 0x400 -> 10 damage, 0x419910).
        if ((player_.flag & TileFlag::kSpike) != 0 && allow_input) {
            if (player_.damage(10, died)) {
                set_last_sfx(16);
            }
            if (died) {
                tsc_vm_.start_event(tsc_, 40, *this);
            }
        }

        if (!died) {
            const std::int32_t life_before = player_.life;
            npcs_.hit_player(player_, weapons_, npc_event, died);
            if (player_.life < life_before) {
                set_last_sfx(16);
            }
            if (died) {
                tsc_vm_.start_event(tsc_, 40, *this);
            } else if (npc_event && (game_flags_ & 4u) == 0) {
                tsc_vm_.start_event(tsc_, *npc_event, *this);
            }
        }

        if (allow_input) {
            if ((triggered_keys & bindings.arms_next) != 0) {
                weapons_.rotate_next();
                set_last_sfx(4);
            } else if ((triggered_keys & bindings.arms_prev) != 0) {
                weapons_.rotate_prev();
                set_last_sfx(4);
            }
            if (weapons_.try_shoot(player_, triggered_keys, bindings)) {
                set_last_sfx(32);
            }
        }

        weapons_.update_bullets(map_, pxa_);

        std::optional<int> break_event;
        npcs_.hit_bullets(weapons_, npc_table_, break_event);
        if (break_event && (game_flags_ & 4u) == 0) {
            tsc_vm_.start_event(tsc_, *break_event, *this);
        }

        // PutMyLife (0x41A1D0) yellow lag bar state update
        if (player_.life_br < player_.life) {
            player_.life_br = player_.life;
        }
        if (player_.life < player_.life_br) {
            if (++player_.life_br_wait > 30) {
                --player_.life_br;
            }
        } else {
            player_.life_br_wait = 0;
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

bool World::open_camp() {
    if (overlay_.mode != OverlayMode::None) {
        return false;
    }
    formats::TscScript script;
    if (!formats::load_tsc_file(data_dir_ / "ArmsItem.tsc", script)) {
        return false;
    }
    overlay_tsc_ = std::move(script);
    overlay_vm_.reset();
    overlay_ = OverlayState{};
    overlay_.mode = OverlayMode::Camp;
    overlay_.camp_scroll_y = 24;
    overlay_.camp_cursor_arms = static_cast<int>(weapons_.selected_slot());
    overlay_.camp_cursor_item = select_item_;

    const auto& slots = weapons_.slots();
    if (slots[static_cast<std::size_t>(overlay_.camp_cursor_arms)].code == 0) {
        overlay_.camp_focus_items = true;
        overlay_vm_.start_event(overlay_tsc_, 5000 + items_[static_cast<std::size_t>(overlay_.camp_cursor_item)], *this);
    } else {
        overlay_vm_.start_event(overlay_tsc_, 1000 + slots[static_cast<std::size_t>(overlay_.camp_cursor_arms)].code, *this);
    }
    set_last_sfx(1);
    return true;
}

bool World::open_minimap() {
    if (overlay_.mode != OverlayMode::None || !has_item(2)) {
        return false;
    }
    overlay_ = OverlayState{};
    overlay_.mode = OverlayMode::MiniMap;
    overlay_.minimap_opening = true;
    overlay_.minimap_closing = false;
    overlay_.minimap_anim = 0;
    overlay_.minimap_reveal_y = 0;
    overlay_.minimap_blink = 0;
    return true;
}

bool World::open_stage_select() {
    if (overlay_.mode != OverlayMode::None) {
        return false;
    }
    formats::TscScript script;
    if (!formats::load_tsc_file(data_dir_ / "StageSelect.tsc", script)) {
        return false;
    }
    overlay_tsc_ = std::move(script);
    overlay_vm_.reset();
    overlay_ = OverlayState{};
    overlay_.mode = OverlayMode::StageSelect;
    overlay_.stage_select_cursor = 0;
    overlay_.stage_select_scroll_y = 54;
    overlay_vm_.start_event(overlay_tsc_, 1000 + permit_stages_[0].index, *this);
    return true;
}

void World::step_camp(std::uint32_t held_keys,
                      std::uint32_t triggered_keys,
                      const core::ActionBindings& bindings) {
    if (overlay_.camp_scroll_y > 16) {
        --overlay_.camp_scroll_y;
    }
    ++overlay_.camp_flash;

    int weapon_count = 0;
    const auto& slots = weapons_.slots();
    while (weapon_count < static_cast<int>(WeaponSystem::kMaxWeapons) &&
           slots[static_cast<std::size_t>(weapon_count)].code != 0) {
        ++weapon_count;
    }

    int item_count = 0;
    while (item_count < static_cast<int>(kMaxItems) &&
           items_[static_cast<std::size_t>(item_count)] != 0) {
        ++item_count;
    }

    if ((game_flags_ & 2u) != 0) {
        if (!overlay_.camp_focus_items) {
            if (weapon_count > 0) {
                if ((triggered_keys & bindings.left) != 0) {
                    overlay_.camp_cursor_arms = (overlay_.camp_cursor_arms + weapon_count - 1) % weapon_count;
                    set_last_sfx(1);
                    overlay_vm_.start_event(overlay_tsc_, 1000 + slots[static_cast<std::size_t>(overlay_.camp_cursor_arms)].code, *this);
                } else if ((triggered_keys & bindings.right) != 0) {
                    overlay_.camp_cursor_arms = (overlay_.camp_cursor_arms + 1) % weapon_count;
                    set_last_sfx(1);
                    overlay_vm_.start_event(overlay_tsc_, 1000 + slots[static_cast<std::size_t>(overlay_.camp_cursor_arms)].code, *this);
                }
            }
            if ((triggered_keys & (bindings.down | bindings.up)) != 0 && item_count > 0) {
                overlay_.camp_focus_items = true;
                if (overlay_.camp_cursor_item >= item_count) {
                    overlay_.camp_cursor_item = 0;
                }
                set_last_sfx(4);
                overlay_vm_.start_event(overlay_tsc_, 5000 + items_[static_cast<std::size_t>(overlay_.camp_cursor_item)], *this);
            }
        } else {
            if (item_count > 0) {
                int next_item = overlay_.camp_cursor_item;
                bool switched_to_arms = false;
                if ((triggered_keys & bindings.left) != 0) {
                    next_item = (next_item + item_count - 1) % item_count;
                } else if ((triggered_keys & bindings.right) != 0) {
                    next_item = (next_item + 1) % item_count;
                } else if ((triggered_keys & bindings.up) != 0) {
                    if (next_item < 6 && weapon_count > 0) {
                        switched_to_arms = true;
                    } else if (next_item >= 6) {
                        next_item -= 6;
                    }
                } else if ((triggered_keys & bindings.down) != 0) {
                    if (next_item + 6 < item_count) {
                        next_item += 6;
                    }
                }

                if (switched_to_arms) {
                    overlay_.camp_focus_items = false;
                    set_last_sfx(4);
                    overlay_vm_.start_event(overlay_tsc_, 1000 + slots[static_cast<std::size_t>(overlay_.camp_cursor_arms)].code, *this);
                } else if (next_item != overlay_.camp_cursor_item) {
                    overlay_.camp_cursor_item = next_item;
                    select_item_ = next_item;
                    set_last_sfx(1);
                    overlay_vm_.start_event(overlay_tsc_, 5000 + items_[static_cast<std::size_t>(next_item)], *this);
                }
            } else if ((triggered_keys & bindings.up) != 0 && weapon_count > 0) {
                overlay_.camp_focus_items = false;
                set_last_sfx(4);
            }
        }
    }

    overlay_vm_.step(overlay_tsc_, *this, held_keys, triggered_keys, bindings);

    if (!overlay_.camp_focus_items) {
        if ((triggered_keys & (bindings.ok | bindings.cancel | bindings.item)) != 0) {
            if ((triggered_keys & bindings.ok) != 0 && weapon_count > 0) {
                weapons_.select_slot(static_cast<std::size_t>(overlay_.camp_cursor_arms));
                set_last_sfx(18);
            }
            overlay_.mode = OverlayMode::None;
            overlay_vm_.reset();
        }
    } else if ((game_flags_ & 2u) != 0) {
        if ((triggered_keys & bindings.ok) != 0 && item_count > 0) {
            set_last_sfx(18);
            overlay_vm_.start_event(overlay_tsc_, 6000 + items_[static_cast<std::size_t>(overlay_.camp_cursor_item)], *this);
        } else if ((triggered_keys & (bindings.cancel | bindings.item)) != 0) {
            overlay_.mode = OverlayMode::None;
            overlay_vm_.reset();
        }
    }
}

void World::step_minimap(std::uint32_t triggered_keys, const core::ActionBindings& bindings) {
    if (overlay_.minimap_opening) {
        if (overlay_.minimap_anim < 8) {
            ++overlay_.minimap_anim;
        } else {
            overlay_.minimap_opening = false;
        }
        return;
    }

    if (overlay_.minimap_closing) {
        if (overlay_.minimap_anim > 0) {
            --overlay_.minimap_anim;
        } else {
            overlay_.mode = OverlayMode::None;
        }
        return;
    }

    if (overlay_.minimap_reveal_y < static_cast<int>(map_.height)) {
        overlay_.minimap_reveal_y = std::min(static_cast<int>(map_.height), overlay_.minimap_reveal_y + 2);
    }
    ++overlay_.minimap_blink;

    if ((triggered_keys & (bindings.ok | bindings.cancel | bindings.map)) != 0) {
        overlay_.minimap_closing = true;
    }
}

void World::step_stage_select(std::uint32_t held_keys,
                              std::uint32_t triggered_keys,
                              const core::ActionBindings& bindings) {
    if (overlay_.stage_select_scroll_y > 46) {
        --overlay_.stage_select_scroll_y;
    }
    ++overlay_.stage_select_flash;

    int count = 0;
    while (count < static_cast<int>(kMaxPermitStages) &&
           permit_stages_[static_cast<std::size_t>(count)].index != 0) {
        ++count;
    }

    if (count > 0) {
        if ((triggered_keys & bindings.left) != 0) {
            overlay_.stage_select_cursor = (overlay_.stage_select_cursor + count - 1) % count;
            set_last_sfx(1);
            overlay_vm_.start_event(overlay_tsc_, 1000 + permit_stages_[static_cast<std::size_t>(overlay_.stage_select_cursor)].index, *this);
        } else if ((triggered_keys & bindings.right) != 0) {
            overlay_.stage_select_cursor = (overlay_.stage_select_cursor + 1) % count;
            set_last_sfx(1);
            overlay_vm_.start_event(overlay_tsc_, 1000 + permit_stages_[static_cast<std::size_t>(overlay_.stage_select_cursor)].index, *this);
        }
    }

    overlay_vm_.step(overlay_tsc_, *this, held_keys, triggered_keys, bindings);

    if ((triggered_keys & bindings.ok) != 0) {
        const int evt = (count > 0) ? permit_stages_[static_cast<std::size_t>(overlay_.stage_select_cursor)].event : 0;
        overlay_.mode = OverlayMode::None;
        overlay_vm_.reset();
        if (evt > 0) {
            tsc_vm_.start_event(tsc_, evt, *this);
        }
    } else if ((triggered_keys & bindings.cancel) != 0) {
        overlay_.mode = OverlayMode::None;
        overlay_vm_.reset();
    }
}

formats::ProfileData World::export_profile() const {
    formats::ProfileData p;
    p.stage = stage_id_;
    p.music = last_bgm_;
    p.x = player_.x;
    p.y = player_.y;
    p.direct = player_.direct;
    p.max_life = static_cast<std::int16_t>(player_.max_life);
    p.star = static_cast<std::int16_t>(player_.star);
    p.life = static_cast<std::int16_t>(player_.life);
    p.select_arms = static_cast<std::int32_t>(weapons_.selected_slot());
    p.select_item = select_item_;
    p.equip = static_cast<std::int32_t>(player_.equip);
    p.unit = player_.unit;
    p.counter = counter_;

    const auto& slots = weapons_.slots();
    for (std::size_t i = 0; i < formats::kProfileArmsCount; ++i) {
        p.arms[i].code = slots[i].code;
        p.arms[i].level = slots[i].level;
        p.arms[i].exp = slots[i].exp;
        p.arms[i].max_num = slots[i].max_ammo;
        p.arms[i].num = slots[i].ammo;
    }

    p.items = items_;
    p.permit_stage = permit_stages_;
    p.permit_mapping = permit_mapping_;
    p.flags.fill(0);
    for (std::size_t i = 0; i < kMaxFlags; ++i) {
        if (flags_[i]) {
            p.flags[i >> 3u] |= static_cast<std::uint8_t>(1u << (i & 7u));
        }
    }
    return p;
}

bool World::import_profile(const formats::ProfileData& p) {
    reset_new_game();

    for (std::size_t i = 0; i < kMaxFlags; ++i) {
        flags_[i] = ((p.flags[i >> 3u] >> (i & 7u)) & 1u) != 0;
    }
    items_ = p.items;
    permit_stages_ = p.permit_stage;
    permit_mapping_ = p.permit_mapping;
    select_item_ = p.select_item;
    counter_ = p.counter;

    if (!transfer_stage(p.stage, 0, 0, 0)) {
        return false;
    }

    player_.set_position(p.x, p.y);
    player_.direct = p.direct;
    player_.max_life = p.max_life;
    player_.life = p.life;
    player_.life_br = p.life;
    player_.star = p.star;
    player_.equip = static_cast<std::uint32_t>(p.equip);
    player_.unit = p.unit;

    std::array<WeaponSlot, WeaponSystem::kMaxWeapons> slots{};
    for (std::size_t i = 0; i < formats::kProfileArmsCount; ++i) {
        slots[i].code = p.arms[i].code;
        slots[i].level = p.arms[i].level;
        slots[i].exp = p.arms[i].exp;
        slots[i].max_ammo = p.arms[i].max_num;
        slots[i].ammo = p.arms[i].num;
    }
    weapons_.set_slots_and_selected(slots, static_cast<std::size_t>(std::max(0, p.select_arms)));

    frame_x_ = player_.x - 160 * kSubpixel;
    frame_y_ = player_.y - 120 * kSubpixel;
    clamp_camera();

    set_bgm(p.music);
    return true;
}

bool World::save_profile_to(const std::filesystem::path& path) const {
    return formats::save_profile(path, export_profile());
}

bool World::load_profile_from(const std::filesystem::path& path) {
    formats::ProfileData p;
    if (!formats::load_profile(path, p)) {
        return false;
    }
    return import_profile(p);
}

bool World::save_profile_default() const {
    if (save_path_.empty()) {
        return false;
    }
    return save_profile_to(save_path_);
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

void World::add_permit_stage(int index, int event) {
    if (index == 0) return;
    for (auto& ps : permit_stages_) {
        if (ps.index == index) {
            ps.event = event;
            return;
        }
    }
    for (auto& ps : permit_stages_) {
        if (ps.index == 0) {
            ps.index = index;
            ps.event = event;
            return;
        }
    }
}

void World::clear_permit_stages() noexcept {
    permit_stages_.fill(formats::ProfilePermitStage{});
}

void World::set_bgm(int id) noexcept {
    prev_bgm_ = last_bgm_;
    last_bgm_ = id;
    audio_queue_.push_back(AudioCommand{AudioCommandType::ChangeMusic, id, 1});
}

void World::fade_bgm() noexcept {
    audio_queue_.push_back(AudioCommand{AudioCommandType::FadeMusic, 0, 1});
}

void World::restore_bgm() noexcept {
    last_bgm_ = prev_bgm_;
    audio_queue_.push_back(AudioCommand{AudioCommandType::RecallMusic, prev_bgm_, 1});
}

void World::set_last_sfx(int id) noexcept {
    last_sfx_ = id;
    audio_queue_.push_back(AudioCommand{AudioCommandType::PlaySfx, id, 1});
}

std::vector<AudioCommand> World::take_audio_commands() {
    auto out = std::move(audio_queue_);
    audio_queue_.clear();
    return out;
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

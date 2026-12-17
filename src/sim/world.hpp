#pragma once

#include "core/input.hpp"
#include "formats/stage_data.hpp"
#include "formats/tsc.hpp"
#include "sim/npc.hpp"
#include "sim/player.hpp"
#include "sim/tsc_vm.hpp"
#include "sim/weapons.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace cs::sim {

class World {
public:
    static constexpr std::size_t kMaxFlags = 8000;
    static constexpr std::size_t kMaxSkipFlags = 64;
    static constexpr std::size_t kMaxItems = 32;

    bool init(std::filesystem::path data_dir,
              std::vector<formats::StageTableEntry> stage_table,
              formats::NpcTable npc_table);

    void reset_new_game();
    bool transfer_stage(int stage_id, int event_id, int tile_x, int tile_y);

    /// Steps one 50 Hz simulation tick matching ModeAction (0x410400).
    void step(std::uint32_t held_keys,
              std::uint32_t triggered_keys,
              const core::ActionBindings& bindings);

    void step_placeholder();

    // Flag & inventory helpers
    void set_flag(int id, bool value);
    [[nodiscard]] bool get_flag(int id) const noexcept;
    void set_skip_flag(int id, bool value);
    [[nodiscard]] bool get_skip_flag(int id) const noexcept;
    void add_item(int code);
    void remove_item(int code);
    [[nodiscard]] bool has_item(int code) const noexcept;

    // Game & camera state
    void set_game_flags(std::uint32_t flags) noexcept { game_flags_ = flags; }
    [[nodiscard]] std::uint32_t game_flags() const noexcept { return game_flags_; }

    void set_bgm(int id) noexcept;
    void restore_bgm() noexcept;
    void set_last_sfx(int id) noexcept { last_sfx_ = id; }

    void start_fade_out(int dir) noexcept;
    void start_fade_in(int dir) noexcept;
    [[nodiscard]] bool is_fade_active() const noexcept { return fade_active_; }
    [[nodiscard]] int fade_alpha_ticks() const noexcept { return fade_ticks_; }

    void set_camera_focus_player(int wait) noexcept;
    void set_camera_focus_npc(int event_id, int wait) noexcept;
    void set_quake(int ticks) noexcept { quake_ticks_ = ticks; }
    void trigger_stage_name_banner() noexcept { stage_name_timer_ = 160; }

    [[nodiscard]] int stage_id() const noexcept { return stage_id_; }
    [[nodiscard]] std::uint64_t stage_generation() const noexcept { return stage_generation_; }
    [[nodiscard]] const formats::StageTableEntry& stage() const noexcept { return current_stage_; }
    [[nodiscard]] const formats::PxmMap& map() const noexcept { return map_; }
    [[nodiscard]] const formats::PxaAttributes& pxa() const noexcept { return pxa_; }
    [[nodiscard]] const formats::NpcTable& npc_table() const noexcept { return npc_table_; }
    [[nodiscard]] const formats::TscScript& script() const noexcept { return tsc_; }

    [[nodiscard]] Player& player() noexcept { return player_; }
    [[nodiscard]] const Player& player() const noexcept { return player_; }
    [[nodiscard]] WeaponSystem& weapons() noexcept { return weapons_; }
    [[nodiscard]] const WeaponSystem& weapons() const noexcept { return weapons_; }
    [[nodiscard]] NpcManager& npcs() noexcept { return npcs_; }
    [[nodiscard]] const NpcManager& npcs() const noexcept { return npcs_; }
    [[nodiscard]] TscVm& tsc_vm() noexcept { return tsc_vm_; }
    [[nodiscard]] const TscVm& tsc_vm() const noexcept { return tsc_vm_; }

    [[nodiscard]] std::int32_t frame_x() const noexcept { return frame_x_; }
    [[nodiscard]] std::int32_t frame_y() const noexcept { return frame_y_; }
    [[nodiscard]] int last_bgm() const noexcept { return last_bgm_; }
    [[nodiscard]] int last_sfx() const noexcept { return last_sfx_; }
    [[nodiscard]] int stage_name_timer() const noexcept { return stage_name_timer_; }
    [[nodiscard]] std::uint64_t tick_count() const noexcept { return tick_count_; }

private:
    void update_camera() noexcept;
    void clamp_camera() noexcept;

    std::filesystem::path data_dir_;
    std::vector<formats::StageTableEntry> stage_table_;
    formats::NpcTable npc_table_;

    int stage_id_ = 0;
    std::uint64_t stage_generation_ = 0;
    formats::StageTableEntry current_stage_{};
    formats::PxmMap map_{};
    formats::PxaAttributes pxa_{};
    formats::TscScript tsc_{};

    Player player_{};
    WeaponSystem weapons_{};
    NpcManager npcs_{};
    TscVm tsc_vm_{};

    std::uint32_t game_flags_ = 3; // bit 0: update world, bit 1: player input, bit 2: TSC running
    std::vector<bool> flags_ = std::vector<bool>(kMaxFlags, false);
    std::vector<bool> skip_flags_ = std::vector<bool>(kMaxSkipFlags, false);
    std::array<int, kMaxItems> items_{};

    std::int32_t frame_x_ = 0;
    std::int32_t frame_y_ = 0;
    int frame_wait_ = 16; // DAT_0049e1d8
    int focus_mode_ = 0; // 0 = player, 1 = NPC
    int focus_event_ = 0;
    int quake_ticks_ = 0;
    int stage_name_timer_ = 0;

    bool fade_active_ = false;
    bool fade_in_ = false;
    int fade_ticks_ = 0; // 0 = clear, 16 = black

    int last_bgm_ = 0;
    int prev_bgm_ = 0;
    int last_sfx_ = 0;
    std::uint64_t tick_count_ = 0;
};

} // namespace cs::sim

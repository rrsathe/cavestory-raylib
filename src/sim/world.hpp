#pragma once

#include "core/input.hpp"
#include "formats/profile.hpp"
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

enum class AudioCommandType : std::uint8_t {
    ChangeMusic,
    FadeMusic,
    RecallMusic,
    PlaySfx,
};

struct AudioCommand {
    AudioCommandType type = AudioCommandType::PlaySfx;
    int id = 0;
    int mode = 1;
};

enum class OverlayMode : std::uint8_t {
    None = 0,
    Camp = 1,        // 0x401D10
    MiniMap = 2,     // 0x414640
    StageSelect = 3, // 0x41DA00
};

struct OverlayState {
    OverlayMode mode = OverlayMode::None;

    // Camp (0x401D10)
    bool camp_focus_items = false;
    int camp_cursor_arms = 0;
    int camp_cursor_item = 0;
    int camp_scroll_y = 24;
    int camp_flash = 0;

    // MiniMap (0x414640)
    int minimap_anim = 0; // 0..8
    bool minimap_opening = false;
    bool minimap_closing = false;
    int minimap_reveal_y = 0;
    std::uint8_t minimap_blink = 0;

    // StageSelect (0x41DA00)
    int stage_select_cursor = 0;
    int stage_select_scroll_y = 54;
    int stage_select_flash = 0;
};

class World {
public:
    static constexpr std::size_t kMaxFlags = 8000;
    static constexpr std::size_t kMaxSkipFlags = 64;
    static constexpr std::size_t kMaxItems = 32;
    static constexpr std::size_t kMaxPermitStages = 8;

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

    // Save/Load (Profile.dat)
    void set_save_path(std::filesystem::path path) { save_path_ = std::move(path); }
    [[nodiscard]] const std::filesystem::path& save_path() const noexcept { return save_path_; }
    [[nodiscard]] formats::ProfileData export_profile() const;
    bool import_profile(const formats::ProfileData& profile);
    bool save_profile_to(const std::filesystem::path& path) const;
    bool load_profile_from(const std::filesystem::path& path);
    bool save_profile_default() const;

    // Flag & inventory helpers
    void set_flag(int id, bool value);
    [[nodiscard]] bool get_flag(int id) const noexcept;
    void set_skip_flag(int id, bool value);
    [[nodiscard]] bool get_skip_flag(int id) const noexcept;
    void add_item(int code);
    void remove_item(int code);
    [[nodiscard]] bool has_item(int code) const noexcept;
    [[nodiscard]] const std::array<int, kMaxItems>& items() const noexcept { return items_; }

    // Teleporter permits (<PS+ / <SLP)
    void add_permit_stage(int index, int event);
    void clear_permit_stages() noexcept;
    [[nodiscard]] const std::array<formats::ProfilePermitStage, kMaxPermitStages>& permit_stages() const noexcept {
        return permit_stages_;
    }

    // Overlays
    bool open_camp();
    bool open_minimap();
    bool open_stage_select();
    [[nodiscard]] const OverlayState& overlay() const noexcept { return overlay_; }
    [[nodiscard]] const TscVm& overlay_tsc_vm() const noexcept { return overlay_vm_; }

    // Game & camera state
    void set_game_flags(std::uint32_t flags) noexcept { game_flags_ = flags; }
    [[nodiscard]] std::uint32_t game_flags() const noexcept { return game_flags_; }

    void set_bgm(int id) noexcept;
    void fade_bgm() noexcept;
    void restore_bgm() noexcept;
    void set_last_sfx(int id) noexcept;
    std::vector<AudioCommand> take_audio_commands();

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
    void step_camp(std::uint32_t held_keys, std::uint32_t triggered_keys, const core::ActionBindings& bindings);
    void step_minimap(std::uint32_t triggered_keys, const core::ActionBindings& bindings);
    void step_stage_select(std::uint32_t held_keys, std::uint32_t triggered_keys, const core::ActionBindings& bindings);

    std::filesystem::path data_dir_;
    std::filesystem::path save_path_;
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

    OverlayState overlay_{};
    formats::TscScript overlay_tsc_{};
    TscVm overlay_vm_{};

    std::uint32_t game_flags_ = 3; // bit 0: update world, bit 1: player input, bit 2: TSC running
    std::vector<bool> flags_ = std::vector<bool>(kMaxFlags, false);
    std::vector<bool> skip_flags_ = std::vector<bool>(kMaxSkipFlags, false);
    std::array<int, kMaxItems> items_{};
    std::array<formats::ProfilePermitStage, kMaxPermitStages> permit_stages_{};
    std::array<std::uint8_t, formats::kProfilePermitMappingBytes> permit_mapping_{};
    int select_item_ = 0;
    std::int32_t counter_ = 0;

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
    std::vector<AudioCommand> audio_queue_;
    std::uint64_t tick_count_ = 0;
};

} // namespace cs::sim

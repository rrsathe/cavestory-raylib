#pragma once

#include "formats/stage_data.hpp"
#include "sim/player.hpp"
#include "sim/weapons.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace cs::sim {

// Verified NPC condition & bit flags (0x46EB50 / 0x471D50 / 0x419030).
namespace NpcCond {
inline constexpr std::uint8_t kAlive = 0x80u;
inline constexpr std::uint8_t kDead  = 0x08u;
} // namespace NpcCond

namespace NpcBits {
inline constexpr std::uint16_t kSolidSoft      = 0x0001u;
inline constexpr std::uint16_t kIgnoreSolid    = 0x0008u;
inline constexpr std::uint16_t kShootable      = 0x0020u;
inline constexpr std::uint16_t kSolidHard      = 0x0040u;
inline constexpr std::uint16_t kRearTopNoHurt  = 0x0080u;
inline constexpr std::uint16_t kEventTouch     = 0x0100u;
inline constexpr std::uint16_t kEventBreak     = 0x0200u;
inline constexpr std::uint16_t kAppearFlag     = 0x0800u;
inline constexpr std::uint16_t kDirRight       = 0x1000u;
inline constexpr std::uint16_t kInteract       = 0x2000u;
inline constexpr std::uint16_t kHideFlag       = 0x4000u;
} // namespace NpcBits

struct Npc {
    std::uint8_t cond = 0;
    std::uint32_t flag = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t xm = 0;
    std::int32_t ym = 0;
    std::int32_t tgt_x = 0;
    std::int32_t tgt_y = 0;

    std::int32_t code_char = 0;
    std::int32_t code_flag = 0;
    std::int32_t code_event = 0;
    std::int32_t surf = 20;
    std::int32_t life = 0;
    std::int32_t exp = 0;
    std::int32_t size = 0;
    std::int32_t direct = 0; // 0 = Left, 2 = Right
    std::uint16_t bits = 0;

    std::int32_t ani_wait = 0;
    std::int32_t ani_no = 0;
    std::int32_t act_no = 0;
    std::int32_t act_wait = 0;
    std::int32_t count1 = 0;
    std::int32_t count2 = 0;
    std::int32_t damage = 0;
    std::int32_t shock = 0;

    PlayerRect hit{};
    PlayerRect view{};

    int src_x = 0;
    int src_y = 0;
    int src_w = 16;
    int src_h = 16;
};

class NpcManager {
public:
    static constexpr std::size_t kMaxNpcs = 512;

    void clear();
    void load_from_pxe(const formats::PxeFile& pxe,
                       const formats::NpcTable& table,
                       const std::vector<bool>& flags);

    bool spawn(std::int32_t code_char,
               std::int32_t x,
               std::int32_t y,
               std::int32_t xm,
               std::int32_t ym,
               std::int32_t direct,
               const formats::NpcTable& table);

    void change_by_event(std::int32_t event_num,
                         std::int32_t code_char,
                         std::int32_t direct,
                         const formats::NpcTable& table);
    void delete_by_event(std::int32_t event_num);
    void animate_by_event(std::int32_t event_num, std::int32_t act_no, std::int32_t direct);
    bool find_position_by_event(std::int32_t event_num, std::int32_t& out_x, std::int32_t& out_y) const noexcept;

    void act_all(const Player& player,
                 const formats::PxmMap& map,
                 const formats::PxaAttributes& pxa,
                 const formats::NpcTable& table);

    void hit_player(Player& player,
                    WeaponSystem& weapons,
                    std::optional<int>& out_trigger_event,
                    bool& out_died);

    void hit_bullets(WeaponSystem& weapons,
                     const formats::NpcTable& table,
                     std::optional<int>& out_trigger_event);

    [[nodiscard]] const std::array<Npc, kMaxNpcs>& npcs() const noexcept { return npcs_; }

private:
    void apply_table_params(Npc& npc, const formats::NpcTable& table);
    void act_single(Npc& npc, const Player& player);

    std::array<Npc, kMaxNpcs> npcs_{};
    std::uint32_t rng_state_ = 0x12345678u;
    int next_rand(int min_v, int max_v) noexcept;
};

} // namespace cs::sim

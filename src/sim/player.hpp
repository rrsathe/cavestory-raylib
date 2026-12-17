#pragma once

#include "core/input.hpp"

#include <cstdint>

namespace cs::sim {

// Verified fixed-point scale from Doukutsu.exe: 512 subpixels = 1 px, 8192 = 1 tile.
inline constexpr std::int32_t kSubpixel = 512;
inline constexpr std::int32_t kTileSubpixel = 16 * kSubpixel; // 8192

// Verified TileFlag bitmasks from HitMyCharMap (0x417E40) & helpers (0x416E30..0x417DB0).
namespace TileFlag {
inline constexpr std::uint32_t kHitLeft         = 0x00000001u;
inline constexpr std::uint32_t kHitTop          = 0x00000002u;
inline constexpr std::uint32_t kHitRight        = 0x00000004u;
inline constexpr std::uint32_t kHitBottom       = 0x00000008u;
inline constexpr std::uint32_t kHitSlopeRight   = 0x00000010u; // 0x10
inline constexpr std::uint32_t kHitSlopeLeft    = 0x00000020u; // 0x20
inline constexpr std::uint32_t kWater           = 0x00000100u; // 0x100
inline constexpr std::uint32_t kSpike           = 0x00000400u; // 0x400
inline constexpr std::uint32_t kBloodWater      = 0x00000800u; // 0x800
inline constexpr std::uint32_t kWindLeft        = 0x00001000u; // 0x1000
inline constexpr std::uint32_t kWindUp          = 0x00002000u; // 0x2000
inline constexpr std::uint32_t kWindRight       = 0x00004000u; // 0x4000
inline constexpr std::uint32_t kWindDown        = 0x00008000u; // 0x8000
inline constexpr std::uint32_t kSlopeFloor1     = 0x00010000u; // 0x54
inline constexpr std::uint32_t kSlopeFloor2     = 0x00020000u; // 0x55
inline constexpr std::uint32_t kSlopeFloor3     = 0x00040000u; // 0x56
inline constexpr std::uint32_t kSlopeFloor4     = 0x00080000u; // 0x57
} // namespace TileFlag

// Verified MyChar condition flags (DAT_0049e638).
namespace PlayerCond {
inline constexpr std::uint8_t kInteract    = 0x01u;
inline constexpr std::uint8_t kHidden      = 0x02u;
inline constexpr std::uint8_t kWalkSound   = 0x04u;
inline constexpr std::uint8_t kAlive       = 0x80u;
} // namespace PlayerCond

struct PlayerRect {
    std::int32_t front = 0;
    std::int32_t top = 0;
    std::int32_t back = 0;
    std::int32_t bottom = 0;
};

struct Player {
    std::uint8_t cond = PlayerCond::kAlive;
    std::uint32_t flag = 0;
    std::int32_t direct = 2; // 0 = Left, 2 = Right
    bool up = false;
    bool down = false;

    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t xm = 0;
    std::int32_t ym = 0;

    std::int32_t tgt_x = 0;
    std::int32_t tgt_y = 0;
    std::int32_t index_x = 0;
    std::int32_t index_y = 0;

    PlayerRect hit{0xA00, 0x1000, 0xA00, 0x1000};
    PlayerRect view{0x1000, 0x1000, 0x1000, 0x1000};

    std::int32_t ani_no = 0;
    std::int32_t ani_wait = 0;
    std::int32_t shock = 0;

    std::int32_t life = 3;
    std::int32_t max_life = 3;
    std::int32_t life_br = 3;
    std::int32_t life_br_wait = 0;
    std::int32_t air = 1000;
    std::int32_t air_get = 0;
    std::int32_t star = 0;
    std::uint32_t equip = 0;
    bool ques = false;
    std::int32_t unit = 0;

    // Current MyChar.pbm source rectangle (AnimationMyChar 0x414BF0).
    int src_x = 0;
    int src_y = 16;
    int src_w = 16;
    int src_h = 16;

    void init();
    void set_position(std::int32_t new_x, std::int32_t new_y);
    void reset_flags() noexcept;

    /// Steps ActMyChar + ActMyChar_Normal (0x4168C0, 0x4156C0).
    void act(bool allow_input,
             std::uint32_t held_keys,
             std::uint32_t triggered_keys,
             const core::ActionBindings& bindings,
             std::uint32_t game_flags);

    /// Updates sprite frame rectangle matching AnimationMyChar (0x414BF0).
    void animate(bool allow_input,
                 std::uint32_t held_keys,
                 const core::ActionBindings& bindings);

    /// Applies damage matching DamageMyChar (0x419910).
    bool damage(std::int32_t amount, bool& out_died);

    void add_life(std::int32_t amount);
    void add_max_life(std::int32_t amount);
};

} // namespace cs::sim

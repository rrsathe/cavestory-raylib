#pragma once

#include "core/config.hpp"

#include <array>
#include <cstdint>

namespace cs::core {

// Verified input bitmasks from WndProc (0x412CA0) and .data defaults (0x493610..0x49363C).
namespace KeyMask {
inline constexpr std::uint32_t kLeft       = 0x00000001u; // VK_LEFT (0x25)
inline constexpr std::uint32_t kRight      = 0x00000002u; // VK_RIGHT (0x27)
inline constexpr std::uint32_t kUp         = 0x00000004u; // VK_UP (0x26)
inline constexpr std::uint32_t kDown       = 0x00000008u; // VK_DOWN (0x28)
inline constexpr std::uint32_t kMap        = 0x00000010u; // 'W' (0x57)
inline constexpr std::uint32_t kX          = 0x00000020u; // 'X' (0x58)
inline constexpr std::uint32_t kZ          = 0x00000040u; // 'Z' (0x5A)
inline constexpr std::uint32_t kS          = 0x00000080u; // 'S' (0x53)
inline constexpr std::uint32_t kA          = 0x00000100u; // 'A' (0x41)
inline constexpr std::uint32_t kShift      = 0x00000200u; // VK_SHIFT (0x10)
inline constexpr std::uint32_t kF1         = 0x00000400u; // VK_F1 (0x70)
inline constexpr std::uint32_t kF2         = 0x00000800u; // VK_F2 (0x71)
inline constexpr std::uint32_t kItem       = 0x00001000u; // 'Q' (0x51)
inline constexpr std::uint32_t kEscape     = 0x00008000u; // VK_ESCAPE (0x1B)
inline constexpr std::uint32_t kComma      = 0x00010000u; // VK_OEM_COMMA (0xBC)
inline constexpr std::uint32_t kPeriod     = 0x00020000u; // VK_OEM_PERIOD (0xBE)
inline constexpr std::uint32_t kSlash      = 0x00040000u; // VK_OEM_2 (0xBF)
inline constexpr std::uint32_t kL          = 0x00080000u; // 'L' (0x4C)
inline constexpr std::uint32_t kPlus       = 0x00100000u; // VK_OEM_PLUS (0xBB)
inline constexpr std::uint32_t kAltUp      = kL | kPlus;  // 0x00180000u (0x412420)
} // namespace KeyMask

struct ActionBindings {
    std::uint32_t left = KeyMask::kLeft;
    std::uint32_t right = KeyMask::kRight;
    std::uint32_t up = KeyMask::kUp;
    std::uint32_t down = KeyMask::kDown;
    std::uint32_t jump = KeyMask::kZ;
    std::uint32_t shot = KeyMask::kX;
    std::uint32_t arms_next = KeyMask::kS;
    std::uint32_t arms_prev = KeyMask::kA;
    std::uint32_t item = KeyMask::kItem;
    std::uint32_t map = KeyMask::kMap;
    std::uint32_t ok = KeyMask::kZ;
    std::uint32_t cancel = KeyMask::kX;
    std::array<std::uint32_t, kJoystickButtonCount> joystick_buttons{};
};

/// Builds logical action masks matching WinMain (0x412420).
[[nodiscard]] ActionBindings build_action_bindings(const ConfigData& cfg, bool weapon_swap_reverse = false);

struct InputState {
    std::uint32_t held = 0;      // gKey (DAT_0049E210)
    std::uint32_t triggered = 0; // gKeyTrg (DAT_0049E214)
    std::uint32_t prev_held = 0; // gKeyOld (DAT_0049E218)

    /// Computes rising-edge triggers matching GetTrg (0x4122E0).
    void update_triggers() noexcept;
    void clear_triggers() noexcept;

    /// Polls raylib keyboard (and optional gamepad 0) into `held`.
    void poll_raylib(const ActionBindings& bindings, bool joystick_enabled);
};

} // namespace cs::core

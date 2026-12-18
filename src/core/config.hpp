#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace cs::core {

inline constexpr std::string_view kConfigProof = "DOUKUTSU20041206";
inline constexpr std::size_t kConfigFileSize = 148;  // 0x94 bytes (0x40AD60)
inline constexpr std::size_t kProofSize = 32;        // 0x00..0x1F
inline constexpr std::size_t kFontNameSize = 64;     // 0x20..0x5F
inline constexpr std::size_t kJoystickButtonCount = 8;

enum class MoveButtonMode : std::int32_t {
  Arrows = 0,
  CommaPeriodSlash = 1,
};

enum class AttackButtonMode : std::int32_t {
  ZJumpXShot = 0,
  XJumpZShot = 1,
};

enum class OkButtonMode : std::int32_t {
  JumpIsOk = 0,
  ShotIsOk = 1,
};

enum class DisplayMode : std::int32_t {
  Fullscreen16 = 0,
  Windowed320x240 = 1,
  Windowed640x480 = 2,
  Fullscreen24 = 3,
  Fullscreen32 = 4,
};

enum class JoystickAction : std::int32_t {
  Jump = 1,
  Shot = 2,
  ArmsNext = 3,
  Item = 4,
  Map = 5,
  ArmsPrev = 6,
};

struct ConfigData {
  std::string proof;
  std::string font_name;
  MoveButtonMode move_button_mode = MoveButtonMode::Arrows;
  AttackButtonMode attack_button_mode = AttackButtonMode::ZJumpXShot;
  OkButtonMode ok_button_mode = OkButtonMode::JumpIsOk;
  DisplayMode display_mode = DisplayMode::Fullscreen16;
  bool use_joystick = true;
  std::array<std::int32_t, kJoystickButtonCount> joystick_button = {2, 1, 5, 6,
                                                                    3, 4, 6, 3};

  [[nodiscard]] bool is_fullscreen() const noexcept;
  [[nodiscard]] int magnification() const noexcept;
  [[nodiscard]] int color_depth_bits() const noexcept;
};

/// Returns default configuration matching DefaultConfigData (0x40AE30).
[[nodiscard]] ConfigData default_config_data() noexcept;

/// Reads and validates a 148-byte Config.dat matching LoadConfigData (0x40AD60).
[[nodiscard]] std::optional<ConfigData> load_config_data(
    const std::filesystem::path& config_path);

}  // namespace cs::core

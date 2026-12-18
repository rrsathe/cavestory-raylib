#include "core/config.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>

namespace cs::core {
namespace {

std::string read_cstr(const std::uint8_t* data, std::size_t max_len) {
  const void* nul = std::memchr(data, '\0', max_len);
  const std::size_t len =
      nul ? static_cast<std::size_t>(static_cast<const std::uint8_t*>(nul) -
                                     data)
          : max_len;
  return std::string(reinterpret_cast<const char*>(data), len);
}

std::int32_t read_le_i32(const std::uint8_t* data) {
  const std::uint32_t u = static_cast<std::uint32_t>(data[0]) |
                          (static_cast<std::uint32_t>(data[1]) << 8) |
                          (static_cast<std::uint32_t>(data[2]) << 16) |
                          (static_cast<std::uint32_t>(data[3]) << 24);
  return static_cast<std::int32_t>(u);
}

}  // namespace

bool ConfigData::is_fullscreen() const noexcept {
  return display_mode == DisplayMode::Fullscreen16 ||
         display_mode == DisplayMode::Fullscreen24 ||
         display_mode == DisplayMode::Fullscreen32;
}

int ConfigData::magnification() const noexcept {
  return display_mode == DisplayMode::Windowed320x240 ? 1 : 2;
}

int ConfigData::color_depth_bits() const noexcept {
  switch (display_mode) {
    case DisplayMode::Fullscreen16:
      return 16;
    case DisplayMode::Fullscreen24:
      return 24;
    case DisplayMode::Fullscreen32:
      return 32;
    case DisplayMode::Windowed320x240:
    case DisplayMode::Windowed640x480:
    default:
      return 0;
  }
}

ConfigData default_config_data() {
  ConfigData cfg;
  cfg.proof.clear();
  cfg.font_name.clear();
  cfg.move_button_mode = MoveButtonMode::Arrows;
  cfg.attack_button_mode = AttackButtonMode::ZJumpXShot;
  cfg.ok_button_mode = OkButtonMode::JumpIsOk;
  cfg.display_mode = DisplayMode::Fullscreen16;
  cfg.use_joystick = true;
  cfg.joystick_button = {2, 1, 5, 6, 3, 4, 6, 3};
  return cfg;
}

bool load_config_data(const std::filesystem::path& config_path,
                      ConfigData& out) {
  out = ConfigData{};
  out.use_joystick = false;
  out.joystick_button.fill(0);

  std::ifstream file(config_path, std::ios::binary);
  if (!file) {
    return false;
  }

  std::array<std::uint8_t, kConfigFileSize> raw{};
  if (!file.read(reinterpret_cast<char*>(raw.data()),
                 static_cast<std::streamsize>(raw.size()))) {
    return false;
  }

  const std::string proof = read_cstr(raw.data(), kProofSize);
  if (proof != kConfigProof) {
    return false;
  }

  out.proof = proof;
  out.font_name = read_cstr(raw.data() + kProofSize, kFontNameSize);
  out.move_button_mode =
      static_cast<MoveButtonMode>(read_le_i32(raw.data() + 0x60));
  out.attack_button_mode =
      static_cast<AttackButtonMode>(read_le_i32(raw.data() + 0x64));
  out.ok_button_mode =
      static_cast<OkButtonMode>(read_le_i32(raw.data() + 0x68));
  out.display_mode = static_cast<DisplayMode>(read_le_i32(raw.data() + 0x6C));
  out.use_joystick = read_le_i32(raw.data() + 0x70) != 0;
  for (std::size_t i = 0; i < kJoystickButtonCount; ++i) {
    out.joystick_button[i] = read_le_i32(raw.data() + 0x74 + i * 4);
  }

  return true;
}

}  // namespace cs::core

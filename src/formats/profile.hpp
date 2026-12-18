#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

namespace cs::formats {

inline constexpr std::size_t kProfileSize =
    0x604;  // 1540 bytes (0x41D040 / 0x41D260)
inline constexpr std::string_view kProfileMagic = "Do041220";
inline constexpr std::string_view kProfileFlagMagic = "FLAG";
inline constexpr std::size_t kProfileArmsCount = 8;
inline constexpr std::size_t kProfileItemsCount = 32;
inline constexpr std::size_t kProfilePermitStageCount = 8;
inline constexpr std::size_t kProfilePermitMappingBytes = 128;
inline constexpr std::size_t kProfileFlagBytes = 1000;

struct ProfileArm {
  std::int32_t code = 0;
  std::int32_t level = 1;
  std::int32_t exp = 0;
  std::int32_t max_num = 0;
  std::int32_t num = 0;
};

struct ProfilePermitStage {
  std::int32_t index = 0;
  std::int32_t event = 0;
};

struct ProfileData {
  std::int32_t stage = 13;
  std::int32_t music = 0;
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t direct = 2;
  std::int16_t max_life = 3;
  std::int16_t star = 0;
  std::int16_t life = 3;
  std::int16_t a = 0;
  std::int32_t select_arms = 0;
  std::int32_t select_item = 0;
  std::int32_t equip = 0;
  std::int32_t unit = 0;
  std::int32_t counter = 0;

  std::array<ProfileArm, kProfileArmsCount> arms{};
  std::array<std::int32_t, kProfileItemsCount> items{};
  std::array<ProfilePermitStage, kProfilePermitStageCount> permit_stage{};
  std::array<std::uint8_t, kProfilePermitMappingBytes> permit_mapping{};
  std::array<std::uint8_t, kProfileFlagBytes> flags{};
};

[[nodiscard]] std::array<std::uint8_t, kProfileSize> serialize_profile(
    const ProfileData& data) noexcept;
[[nodiscard]] std::optional<ProfileData> deserialize_profile(
    std::span<const std::uint8_t> bytes);
[[nodiscard]] bool save_profile(const std::filesystem::path& path,
                                const ProfileData& data);
[[nodiscard]] std::optional<ProfileData> load_profile(
    const std::filesystem::path& path);
[[nodiscard]] bool profile_exists(const std::filesystem::path& path);

}  // namespace cs::formats

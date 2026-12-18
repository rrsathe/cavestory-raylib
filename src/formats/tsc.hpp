#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cs::formats {

struct TscOpcodeInfo {
  std::string_view code;
  std::uint8_t arg_count;
};

struct TscCommand {
  std::string code;
  std::array<int, 4> args{};
  std::uint8_t arg_count = 0;
};

struct TscEvent {
  int id = 0;
  std::size_t offset = 0;
  std::string body;
  std::vector<TscCommand> commands;
};

struct TscScript {
  std::string text;
  std::vector<TscEvent> events;

  [[nodiscard]] const TscEvent* find_event(int id) const noexcept;
};

/// Decrypts raw TSC bytes in-place using EncryptionBinaryData2 (0x4215C0).
void decrypt_tsc_inplace(std::span<std::uint8_t> buf) noexcept;

/// Looks up one of the 90 verified TSC opcodes from TextScriptProc (0x422510).
[[nodiscard]] std::optional<TscOpcodeInfo> find_tsc_opcode(
    std::string_view code) noexcept;

/// Parses 4-digit ASCII argument using GetTextScriptNo (0x421900).
[[nodiscard]] int parse_tsc_number(std::string_view four_chars) noexcept;

/// Loads and decrypts a single .tsc file (e.g. ArmsItem.tsc, Credit.tsc).
[[nodiscard]] std::optional<TscScript> load_tsc_file(
    const std::filesystem::path& path);

/// Loads and decrypts Head.tsc + stage .tsc, concatenated as in LoadTextScript2 (0x421750).
[[nodiscard]] std::optional<TscScript> load_stage_tsc(
    const std::filesystem::path& data_dir,
    const std::filesystem::path& stage_tsc_relpath);

}  // namespace cs::formats

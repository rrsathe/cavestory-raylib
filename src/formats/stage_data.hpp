#pragma once

#include "formats/pe_resources.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace cs::formats {

// Verified stage table location in Doukutsu.exe .data (0x420BE0).
inline constexpr std::uint32_t kStageTableVa = 0x4937B0u;
inline constexpr std::size_t kStageTableCount = 95;
inline constexpr std::size_t kStageTableEntrySize = 200; // 0xC8 bytes

struct PxmMap {
    std::uint8_t version = 0;
    std::uint16_t width = 0;
    std::uint16_t height = 0;
    std::vector<std::uint8_t> tiles;

    [[nodiscard]] std::uint8_t tile_at(int x, int y) const noexcept;
};

struct PxaAttributes {
    std::array<std::uint8_t, 256> attrs{};

    /// Returns tile attribute at (x, y); out-of-bounds returns 0 (GetAttribute 0x4139A0).
    [[nodiscard]] std::uint8_t attribute_at(const PxmMap& map, int x, int y) const noexcept;
};

struct PxeEntity {
    std::int16_t x = 0;
    std::int16_t y = 0;
    std::int16_t flag_num = 0;
    std::int16_t event_num = 0;
    std::int16_t code_char = 0;
    std::uint16_t bits = 0;
};

struct PxeFile {
    std::vector<PxeEntity> entities;
};

struct NpcRect8 {
    std::uint8_t front = 0;
    std::uint8_t top = 0;
    std::uint8_t back = 0;
    std::uint8_t bottom = 0;
};

struct NpcTableEntry {
    std::uint16_t bits = 0;
    std::uint16_t life = 0;
    std::uint8_t surf = 0;
    std::uint8_t hit_voice = 0;
    std::uint8_t destroy_voice = 0;
    std::uint8_t size = 0;
    std::int32_t exp = 0;
    std::int32_t damage = 0;
    NpcRect8 hit{};
    NpcRect8 view{};
};

struct NpcTable {
    std::vector<NpcTableEntry> entries;
};

struct StageTableEntry {
    std::string parts;
    std::string map;
    std::int32_t bk_type = 0;
    std::string back;
    std::string npc;
    std::string boss;
    std::int8_t boss_no = 0;
    std::string name;
};

bool load_pxm(const std::filesystem::path& path, PxmMap& out);
bool load_pxa(const std::filesystem::path& path, PxaAttributes& out);
bool load_pxe(const std::filesystem::path& path, PxeFile& out);
bool load_npc_table(const std::filesystem::path& path, NpcTable& out);
bool load_stage_table_from_exe(const PeResourceArchive& pe, std::vector<StageTableEntry>& out);

} // namespace cs::formats

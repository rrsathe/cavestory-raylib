#include "formats/pe_resources.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::uint32_t kStageTableVa = 0x4937B0u;
constexpr std::size_t kStageTableCount = 95;
constexpr std::size_t kStageTableEntrySize = 200;

constexpr std::array<std::string_view, 42> kMusicTable = {{
    "XXXX",     "WANPAKU", "ANZEN",   "GAMEOVER", "GRAVITY",  "WEED",
    "MDOWN2",   "FIREEYE", "VIVI",    "MURA",     "FANFALE1", "GINSUKE",
    "CEMETERY", "PLANT",   "KODOU",   "FANFALE3", "FANFALE2", "DR",
    "ESCAPE",   "JENKA",   "MAZE",    "ACCESS",   "IRONH",    "GRAND",
    "Curly",    "OSIDE",   "REQUIEM", "WANPAK2",  "QUIET",    "LASTCAVE",
    "BALCONY",  "LASTBTL", "LASTBT3", "ENDING",   "ZONBIE",   "BDOWN",
    "HELL",     "JENKA2",  "MARINE",  "BALLOS",   "TOROKO",   "WHITE",
}};

struct PixToneTableEntry {
  std::uint32_t va = 0;
  int layer_count = 0;
  int sfx_id = 0;
};

constexpr std::array<PixToneTableEntry, 87> kPixToneEntries = {{
    {0x48F940, 2, 0x20}, {0x48FA20, 2, 0x21}, {0x48FB00, 2, 0x22},
    {0x48FBE0, 1, 0x0F}, {0x48FC50, 1, 0x18}, {0x48FCC0, 1, 0x17},
    {0x48FD30, 2, 0x32}, {0x48FE10, 2, 0x33}, {0x4907B0, 1, 0x01},
    {0x4909E0, 1, 0x02}, {0x4911C0, 1, 0x1D}, {0x4913F0, 1, 0x2B},
    {0x491460, 3, 0x2C}, {0x4915B0, 1, 0x2D}, {0x491620, 1, 0x2E},
    {0x491700, 1, 0x2F}, {0x490EB0, 3, 0x23}, {0x491000, 3, 0x27},
    {0x48FEF0, 2, 0x34}, {0x490580, 2, 0x35}, {0x48FFD0, 2, 0x46},
    {0x4900B0, 2, 0x47}, {0x490190, 2, 0x48}, {0x490660, 1, 0x05},
    {0x490740, 1, 0x0B}, {0x490890, 1, 0x04}, {0x490D60, 2, 0x19},
    {0x490E40, 1, 0x1B}, {0x4910E0, 2, 0x1C}, {0x490A50, 1, 0x0E},
    {0x490350, 2, 0x10}, {0x490430, 3, 0x11}, {0x490820, 1, 0x12},
    {0x490900, 2, 0x14}, {0x4906D0, 1, 0x16}, {0x490B30, 2, 0x1A},
    {0x490C10, 1, 0x15}, {0x490C80, 2, 0x0C}, {0x491230, 2, 0x26},
    {0x491310, 1, 0x1F}, {0x491380, 1, 0x2A}, {0x491770, 1, 0x30},
    {0x4917E0, 2, 0x31}, {0x4918C0, 1, 100},  {0x491930, 3, 0x65},
    {0x491A80, 2, 0x36}, {0x491B60, 2, 0x66}, {0x491C40, 2, 0x67},
    {0x491CB0, 1, 0x68}, {0x491D20, 1, 0x69}, {0x491D90, 2, 0x6A},
    {0x491E70, 1, 0x6B}, {0x491EE0, 1, 0x1E}, {0x491F50, 1, 0x6C},
    {0x491FC0, 1, 0x6D}, {0x492030, 1, 0x6E}, {0x4920A0, 1, 0x6F},
    {0x492110, 1, 0x70}, {0x492180, 1, 0x71}, {0x4921F0, 2, 0x72},
    {0x4922D0, 2, 0x96}, {0x4923B0, 2, 0x97}, {0x492490, 1, 0x98},
    {0x492500, 1, 0x99}, {0x492570, 2, 0x9A}, {0x4929D0, 2, 0x9B},
    {0x492650, 2, 0x38}, {0x492730, 2, 0x28}, {0x492730, 2, 0x29},
    {0x492810, 2, 0x25}, {0x4928F0, 2, 0x39}, {0x492AB0, 3, 0x73},
    {0x492C00, 1, 0x68}, {0x492C70, 3, 0x74}, {0x492DC0, 2, 0x3A},
    {0x492EA0, 2, 0x37}, {0x492F80, 2, 0x75}, {0x493060, 1, 0x3B},
    {0x4930D0, 1, 0x3C}, {0x493140, 1, 0x3D}, {0x4931B0, 2, 0x3E},
    {0x493290, 2, 0x3F}, {0x493370, 2, 0x40}, {0x493450, 1, 0x41},
    {0x4934C0, 1, 0x03}, {0x493530, 1, 0x06}, {0x4935A0, 1, 0x07},
}};

std::int32_t read_i32_le(const std::uint8_t* p) noexcept {
  const std::uint32_t u = static_cast<std::uint32_t>(p[0]) |
                          (static_cast<std::uint32_t>(p[1]) << 8) |
                          (static_cast<std::uint32_t>(p[2]) << 16) |
                          (static_cast<std::uint32_t>(p[3]) << 24);
  return static_cast<std::int32_t>(u);
}

double read_f64_le(const std::uint8_t* p) noexcept {
  double v = 0.0;
  std::memcpy(&v, p, sizeof(double));
  return v;
}

std::string read_cstr(const std::uint8_t* p, std::size_t max_len) {
  const void* nul = std::memchr(p, '\0', max_len);
  const std::size_t len =
      nul ? static_cast<std::size_t>(static_cast<const std::uint8_t*>(nul) - p)
          : max_len;
  return std::string(reinterpret_cast<const char*>(p), len);
}

std::string escape_cpp_str(std::string_view s) {
  std::string out = "\"";
  for (char ch : s) {
    if (ch == '\\' || ch == '"') {
      out.push_back('\\');
      out.push_back(ch);
    } else {
      out.push_back(ch);
    }
  }
  out.push_back('"');
  return out;
}

std::string fmt_double(double v) {
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.17g", v);
  std::string s(buf);
  if (s.find('.') == std::string::npos && s.find('e') == std::string::npos &&
      s.find('E') == std::string::npos) {
    s += ".0";
  }
  return s;
}

bool write_binary(const std::filesystem::path& path,
                  const std::vector<std::uint8_t>& bytes) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) {
    return false;
  }
  f.write(reinterpret_cast<const char*>(bytes.data()),
          static_cast<std::streamsize>(bytes.size()));
  return f.good();
}

}  // namespace

int main(int argc, char* argv[]) {
  if (argc < 3) {
    std::cerr
        << "Usage: cavestory-extract <path/to/Doukutsu.exe> <repo_root>\n";
    return 2;
  }
  const std::filesystem::path exe_path = argv[1];
  const std::filesystem::path repo_root = argv[2];

  cs::formats::PeResourceArchive pe;
  if (!pe.load(exe_path)) {
    std::cerr << "Failed to load PE: " << exe_path << '\n';
    return 1;
  }

  // 1. Export WAVE100 -> assets/audio/wave100.bin
  const auto wave100 = pe.find("WAVE", "WAVE100");
  if (!wave100 || wave100->size != 25600) {
    std::cerr << "Missing WAVE100 resource\n";
    return 1;
  }
  if (!write_binary(repo_root / "assets" / "audio" / "wave100.bin",
                    pe.read_payload(*wave100))) {
    std::cerr << "Failed to write wave100.bin\n";
    return 1;
  }

  // 2. Export 42 ORG tracks -> assets/audio/org/<NAME>.org
  const auto org_entries = pe.list_by_type("ORG");
  auto equals_nocase = [](std::string_view a, std::string_view b) {
    if (a.size() != b.size())
      return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
      const char ca =
          (a[i] >= 'a' && a[i] <= 'z') ? static_cast<char>(a[i] - 32) : a[i];
      const char cb =
          (b[i] >= 'a' && b[i] <= 'z') ? static_cast<char>(b[i] - 32) : b[i];
      if (ca != cb)
        return false;
    }
    return true;
  };
  for (const auto name : kMusicTable) {
    const cs::formats::PeResourceEntry* matched = nullptr;
    for (const auto& e : org_entries) {
      if (equals_nocase(e.name, name)) {
        matched = &e;
        break;
      }
    }
    if (matched == nullptr) {
      std::cerr << "Missing ORG resource: " << name << '\n';
      return 1;
    }
    const auto bytes = pe.read_payload(*matched);
    if (!write_binary(repo_root / "assets" / "audio" / "org" /
                          (std::string(name) + ".org"),
                      bytes)) {
      std::cerr << "Failed to write ORG: " << name << '\n';
      return 1;
    }
  }

  // 3. Generate src/formats/stage_table_data.cpp (95 entries from 0x4937B0)
  {
    const auto raw = pe.read_virtual_range(
        kStageTableVa,
        static_cast<std::uint32_t>(kStageTableCount * kStageTableEntrySize));
    if (raw.size() != kStageTableCount * kStageTableEntrySize) {
      std::cerr << "Failed to read stage table from VA 0x4937B0\n";
      return 1;
    }
    std::ofstream out(repo_root / "src" / "formats" / "stage_table_data.cpp",
                      std::ios::trunc);
    out << "#include \"formats/stage_data.hpp\"\n\n"
        << "#include <array>\n"
        << "#include <string_view>\n\n"
        << "namespace cs::formats {\n"
        << "namespace {\n\n"
        << "struct StageTableRawEntry {\n"
        << "  std::string_view parts;\n"
        << "  std::string_view map;\n"
        << "  std::int32_t bk_type;\n"
        << "  std::string_view back;\n"
        << "  std::string_view npc;\n"
        << "  std::string_view boss;\n"
        << "  std::int8_t boss_no;\n"
        << "  std::string_view name;\n"
        << "};\n\n"
        << "constexpr std::array<StageTableRawEntry, kStageTableCount> "
           "kBuiltinStageTable = {{\n";
    for (std::size_t i = 0; i < kStageTableCount; ++i) {
      const std::uint8_t* p = raw.data() + i * kStageTableEntrySize;
      const std::string parts = read_cstr(p + 0x00, 0x20);
      const std::string map = read_cstr(p + 0x20, 0x20);
      const std::int32_t bk_type = read_i32_le(p + 0x40);
      const std::string back = read_cstr(p + 0x44, 0x20);
      const std::string npc = read_cstr(p + 0x64, 0x20);
      const std::string boss = read_cstr(p + 0x84, 0x20);
      const int boss_no = static_cast<int>(static_cast<std::int8_t>(p[0xA4]));
      const std::string name = read_cstr(p + 0xA5, 0x23);
      out << "    {" << escape_cpp_str(parts) << ", " << escape_cpp_str(map)
          << ", " << bk_type << ", " << escape_cpp_str(back) << ", "
          << escape_cpp_str(npc) << ", " << escape_cpp_str(boss) << ", "
          << boss_no << ", " << escape_cpp_str(name) << "},\n";
    }
    out << "}};\n\n"
        << "}  // namespace\n\n"
        << "std::vector<StageTableEntry> builtin_stage_table() {\n"
        << "  std::vector<StageTableEntry> out;\n"
        << "  out.reserve(kBuiltinStageTable.size());\n"
        << "  for (const auto& raw : kBuiltinStageTable) {\n"
        << "    StageTableEntry e;\n"
        << "    e.parts = std::string(raw.parts);\n"
        << "    e.map = std::string(raw.map);\n"
        << "    e.bk_type = raw.bk_type;\n"
        << "    e.back = std::string(raw.back);\n"
        << "    e.npc = std::string(raw.npc);\n"
        << "    e.boss = std::string(raw.boss);\n"
        << "    e.boss_no = raw.boss_no;\n"
        << "    e.name = std::string(raw.name);\n"
        << "    out.push_back(std::move(e));\n"
        << "  }\n"
        << "  return out;\n"
        << "}\n\n"
        << "}  // namespace cs::formats\n";
  }

  // 4. Generate src/audio/pixtone_data.cpp (87 entries from 0x411390)
  {
    std::ofstream out(repo_root / "src" / "audio" / "pixtone_data.cpp",
                      std::ios::trunc);
    out << "#include \"audio/pixtone.hpp\"\n\n"
        << "#include <array>\n\n"
        << "namespace cs::audio {\n"
        << "namespace {\n\n";

    std::size_t total_layers = 0;
    for (const auto& e : kPixToneEntries) {
      total_layers += static_cast<std::size_t>(e.layer_count);
    }

    out << "constexpr std::array<PixToneParameter, " << total_layers
        << "> kBuiltinPixToneLayers = {{\n";
    for (const auto& e : kPixToneEntries) {
      const std::size_t bytes_needed =
          static_cast<std::size_t>(e.layer_count) * 0x70u;
      const auto raw =
          pe.read_virtual_range(e.va, static_cast<std::uint32_t>(bytes_needed));
      if (raw.size() != bytes_needed) {
        std::cerr << "Failed to read PixTone VA 0x" << std::hex << e.va << '\n';
        return 1;
      }
      for (int l = 0; l < e.layer_count; ++l) {
        const std::uint8_t* p =
            raw.data() + static_cast<std::size_t>(l) * 0x70u;
        out << "    {" << read_i32_le(p + 0x00) << ", " << read_i32_le(p + 0x04)
            << ", {" << read_i32_le(p + 0x08) << ", "
            << fmt_double(read_f64_le(p + 0x10)) << ", "
            << read_i32_le(p + 0x18) << ", " << read_i32_le(p + 0x1C) << "}, {"
            << read_i32_le(p + 0x20) << ", "
            << fmt_double(read_f64_le(p + 0x28)) << ", "
            << read_i32_le(p + 0x30) << ", " << read_i32_le(p + 0x34) << "}, {"
            << read_i32_le(p + 0x38) << ", "
            << fmt_double(read_f64_le(p + 0x40)) << ", "
            << read_i32_le(p + 0x48) << ", " << read_i32_le(p + 0x4C) << "}, "
            << read_i32_le(p + 0x50) << ", " << read_i32_le(p + 0x54) << ", "
            << read_i32_le(p + 0x58) << ", " << read_i32_le(p + 0x5C) << ", "
            << read_i32_le(p + 0x60) << ", " << read_i32_le(p + 0x64) << ", "
            << read_i32_le(p + 0x68) << "},\n";
      }
    }
    out << "}};\n\n";

    out << "constexpr std::array<PixToneSoundDef, " << kPixToneEntries.size()
        << "> kBuiltinPixToneDefs = {{\n";
    std::size_t offset = 0;
    for (const auto& e : kPixToneEntries) {
      out << "    {" << e.sfx_id << ", " << offset << ", " << e.layer_count
          << "},\n";
      offset += static_cast<std::size_t>(e.layer_count);
    }
    out << "}};\n\n"
        << "}  // namespace\n\n"
        << "std::span<const PixToneParameter> builtin_pixtone_layers() {\n"
        << "  return kBuiltinPixToneLayers;\n"
        << "}\n\n"
        << "std::span<const PixToneSoundDef> builtin_pixtone_defs() {\n"
        << "  return kBuiltinPixToneDefs;\n"
        << "}\n\n"
        << "}  // namespace cs::audio\n";
  }

  std::cout << "Extracted WAVE100, " << kMusicTable.size() << " ORG files, "
            << kStageTableCount << " stage entries, and "
            << kPixToneEntries.size() << " PixTone SFX defs.\n";
  return 0;
}
